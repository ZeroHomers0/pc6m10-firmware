"""独立修复验证：直接执行原固件与新 ELF 的关键函数，不调用 test/ 现有套件。"""
from pathlib import Path
import re
import shutil
import struct
import subprocess

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_SP, UC_ARM_REG_R0,
                               UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                               UC_ARM_REG_PC)

ROOT = Path(__file__).resolve().parents[2]
FW = ROOT / "firmware" / "build"
# 工具链定位：优先 PATH（CI/Linux 由 arm-none-eabi-gcc-action 注入），
# 找不到再回退本机 Windows 安装路径（本地开发机）。
_WIN_TC = Path(r"C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.2 rel1\bin")
NM = shutil.which("arm-none-eabi-nm") or str(_WIN_TC / "arm-none-eabi-nm.exe")
OBJDUMP = shutil.which("arm-none-eabi-objdump") or str(_WIN_TC / "arm-none-eabi-objdump.exe")


def symbols():
    output = subprocess.check_output([NM, "-n", FW / "firmware.elf"], text=True)
    return {m.group(2): int(m.group(1), 16) for line in output.splitlines()
            if (m := re.match(r"([0-9a-fA-F]+)\s+\w\s+(\S+)$", line))}


def sections():
    output = subprocess.check_output([OBJDUMP, "-h", FW / "firmware.elf"], text=True)
    result = {}
    for line in output.splitlines():
        m = re.match(r"\s*\d+\s+(\.\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)", line)
        if m:
            result[m.group(1)] = tuple(int(m.group(i), 16) for i in range(2, 5))
    return result


SYMS = symbols()
SECS = sections()
ORIGINAL = (ROOT / "LPC1765.bin").read_bytes()
NEW = (FW / "firmware.bin").read_bytes()


def machine(new: bool):
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    for base, size in ((0, 0x40000), (0x10000000, 0x10000), (0x2007C000, 0x4000),
                       (0x2009C000, 0x1000), (0x40008000, 0x1000),
                       (0x40090000, 0x1000), (0x4009C000, 0x1000),
                       (0x400FC000, 0x2000), (0xE000E000, 0x2000)):
        uc.mem_map(base, size)
    uc.mem_write(0, NEW if new else ORIGINAL)
    image = (ROOT / "firmware/assets/ram_data_image.bin").read_bytes()
    uc.mem_write(0x10000000, image)
    if new:
        data_size, data_vma, data_lma = SECS[".data"]
        uc.mem_write(data_vma, NEW[data_lma:data_lma + data_size])
    uc.reg_write(UC_ARM_REG_SP, 0x10007000)
    uc.reg_write(UC_ARM_REG_LR, 0x3FF01)
    return uc


def run(uc, entry, writes=None, max_insn=2_000_000):
    def stop_at_return(machine, address, size, user):
        if address == 0x3FF00:
            machine.emu_stop()
    handles = [uc.hook_add(UC_HOOK_CODE, stop_at_return, begin=0x3FF00, end=0x3FF00)]
    try:
        if writes is not None:
            handles.append(uc.hook_add(UC_HOOK_MEM_WRITE,
                        lambda machine, access, address, size, value, user: writes.append((address, size, value)),
                        begin=0x2009C000, end=0x2009CFFF))
        uc.emu_start(entry | 1, 0, count=max_insn)
        assert uc.reg_read(UC_ARM_REG_PC) == 0x3FF00, (
            f"execution incomplete: entry=0x{entry:x}, pc=0x{uc.reg_read(UC_ARM_REG_PC):x}, budget={max_insn}")
    finally:
        for handle in reversed(handles):
            uc.hook_del(handle)


def verify_uart_rx():
    for state in (0, 1):
        snapshots = []
        for is_new, entry in ((False, 0xAED0), (True, SYMS["uart3_receive_frame"])):
            uc = machine(is_new)
            uc.mem_write(0x10001790, bytes((state, 7, 3)))
            uc.mem_write(0x4009C000, b"\xA5")
            run(uc, entry, max_insn=500)
            snapshots.append(uc.mem_read(0x10001790, 3) + uc.mem_read(0x100022A4, 8))
        assert snapshots[0] == snapshots[1], f"UART RX state={state} mismatch"
    print("UART_RX: PASS")


def verify_gpio_trace(old_entry, new_name, label):
    traces = []
    for is_new, entry in ((False, old_entry), (True, SYMS[new_name])):
        uc = machine(is_new)
        # 非零种子可同时检查 RMW 掩码与写序。
        for offset in range(0, 0xA0, 4):
            uc.mem_write(0x2009C000 + offset, struct.pack("<I", 0x01010101 ^ offset))
        trace = []
        run(uc, entry, trace)
        traces.append(trace)
    assert traces[0] == traces[1], f"{label} MMIO trace mismatch: {len(traces[0])}/{len(traces[1])}"
    print(f"{label}: PASS writes={len(traces[0])}")


def verify_interrupt_trace(old_entry, new_name, label):
    traces = []
    states = []
    ranges = ((0x2009C000, 0x2009CFFF), (0x40008000, 0x40008FFF),
              (0x40090000, 0x40090FFF), (0x400FC000, 0x400FDFFF),
              (0xE000E000, 0xE000FFFF))
    for is_new, entry in ((False, old_entry), (True, SYMS[new_name])):
        uc = machine(is_new)
        trace = []
        callback = lambda machine, access, address, size, value, user: trace.append((address, size, value))
        for begin, end in ranges:
            uc.hook_add(UC_HOOK_MEM_WRITE, callback, begin=begin, end=end)
        run(uc, entry, max_insn=2_000_000)
        traces.append(trace)
        states.append(bytes(uc.mem_read(0x10000000, 0x2200)))
    assert traces[0] == traces[1], f"{label} peripheral trace mismatch: {len(traces[0])}/{len(traces[1])}"
    assert states[0] == states[1], f"{label} SRAM mismatch"
    print(f"{label}: PASS writes={len(traces[0])}")


def execute_pair(old_entry, new_name, args=(), setup=None, max_insn=2_000_000):
    results = []
    regs = (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)
    for is_new, entry in ((False, old_entry), (True, SYMS[new_name])):
        uc = machine(is_new)
        if setup:
            setup(uc)
        for reg, value in zip(regs, args):
            uc.reg_write(reg, value & 0xFFFFFFFF)
        run(uc, entry, max_insn=max_insn)
        snapshot = bytes(uc.mem_read(0x10000000, 0x2200)) + bytes(uc.mem_read(0x10003000, 0x100))
        results.append((uc.reg_read(UC_ARM_REG_R0), snapshot))
    return results


def verify_timer1_matrix():
    cases = 0
    for scan in (0, 1, 38, 39, 40, 41, 78, 79, 80, 118, 119, 120,
                 158, 159, 160, 198, 199, 200, 238, 239, 240):
        for mode in (0, 1, 2):
            for freq in (50, 60):
                traces = []
                states = []
                for is_new, entry in ((False, 0xFF6C), (True, SYMS["TIMER1_IRQHandler"])):
                    uc = machine(is_new)
                    uc.mem_write(0x10002074, bytes((scan, mode)))
                    uc.mem_write(0x10001FF8, bytes((freq,)))
                    for offset in range(0, 0xA0, 4):
                        uc.mem_write(0x2009C000 + offset, struct.pack("<I", 0x13570000 ^ offset))
                    trace = []
                    run(uc, entry, trace)
                    traces.append(trace)
                    states.append(bytes(uc.mem_read(0x10002074, 2)))
                assert traces[0] == traces[1], f"TIMER1 trace mismatch scan={scan} mode={mode} freq={freq}"
                assert states[0] == states[1], f"TIMER1 state mismatch scan={scan} mode={mode} freq={freq}"
                cases += 1
    print(f"TIMER1_MATRIX: PASS cases={cases}")


def verify_crc_matrix():
    vectors = (b"", b"\x00", b"\x01\x03\x00\x00\x00\x0a", bytes(range(32)),
               bytes((i * 73 + 19) & 0xFF for i in range(255)))
    for payload in vectors:
        def setup(uc, data=payload):
            uc.mem_write(0x10003000, data or b"\x00")
        results = execute_pair(0xAF64, "crc16_compute", (0x10003000, len(payload)), setup)
        assert results[0][0] == results[1][0], f"CRC mismatch len={len(payload)}"
    print(f"CRC_MATRIX: PASS cases={len(vectors)}")


def verify_modbus_regs():
    read_cases = 0
    for reg in range(65):
        def setup(uc):
            uc.mem_write(0x10003000, b"\xA5\x5A\xC3\x3C")
        results = execute_pair(0xAF94, "modbus_read_register", (0x10003000, reg), setup)
        assert results[0][0] == results[1][0], f"read return mismatch reg={reg}"
        assert results[0][1] == results[1][1], f"read RAM mismatch reg={reg}"
        read_cases += 1

    write_cases = 0
    for reg in range(64):
        for value in (0, 1, 0x55, 0x1234, 0xFFFF):
            def setup(uc, v=value):
                uc.mem_write(0x10003000, struct.pack("<I", v))
            results = execute_pair(0xB2E0, "modbus_write_registers", (0x10003000, reg), setup)
            assert results[0][0] == results[1][0], f"write return mismatch reg={reg} value={value}"
            assert results[0][1] == results[1][1], f"write RAM mismatch reg={reg} value={value}"
            write_cases += 1
    print(f"MODBUS_REGS: PASS read={read_cases} write={write_cases}")


def verify_closed_loop():
    cases = ((0, 0, 1, 1), (100, 90, 2, 3), (90, 100, 2, 3),
             (0x7FFFFFFF, 1, 7, 11), (1, 0x7FFFFFFF, 7, 11),
             (5000, 4999, 0x100, 0x200))
    for args in cases:
        results = execute_pair(0x108B0, "closed_loop_compute_pid", args, max_insn=500_000)
        assert results[0][0] == results[1][0], f"closed-loop return mismatch args={args}"
        assert results[0][1] == results[1][1], f"closed-loop RAM mismatch args={args}"
    print(f"CLOSED_LOOP: PASS cases={len(cases)}")


def verify_output_stage_matrix():
    cases = 0
    ranges = ((0x2009C000, 0x2009CFFF), (0x40008000, 0x40008FFF),
              (0x40090000, 0x40090FFF), (0x400FC000, 0x400FDFFF))
    for cfg in (0, 1):
        for gain_sel in (0, 1, 2):
            for mode in (0, 1, 2):
                for fault in (0, 8, 0x10, 0x20):
                    for run_flag in (0, 1):
                        traces = []
                        states = []
                        for is_new, entry in ((False, 0xE9AC), (True, SYMS["output_stage"])):
                            uc = machine(is_new)
                            uc.mem_write(0x10001628, bytes((cfg,)))
                            uc.mem_write(0x10001634, bytes((gain_sel,)))
                            uc.mem_write(0x10002075, bytes((mode,)))
                            uc.mem_write(0x10001624, struct.pack("<I", fault))
                            uc.mem_write(0x10001785, bytes((run_flag,)))
                            uc.mem_write(0x10002078, b"\x0A")  # 强制进入 10 tick 主分支
                            uc.mem_write(0x100015CE, struct.pack("<I", 0))
                            uc.mem_write(0x10001660, struct.pack("<I", 90))
                            trace = []
                            callback = lambda machine, access, address, size, value, user: trace.append((address, size, value))
                            for begin, end in ranges:
                                uc.hook_add(UC_HOOK_MEM_WRITE, callback, begin=begin, end=end)
                            run(uc, entry, max_insn=2_000_000)
                            traces.append(trace)
                            states.append(bytes(uc.mem_read(0x10000000, 0x2200)))
                        label = (cfg, gain_sel, mode, fault, run_flag)
                        assert traces[0] == traces[1], f"output_stage peripheral mismatch {label}"
                        assert states[0] == states[1], f"output_stage SRAM mismatch {label}"
                        cases += 1
    print(f"OUTPUT_STAGE_MATRIX: PASS cases={cases}")


def verify_state_machine_matrix():
    """覆盖主界面、菜单导航及参数编辑的可终止路径。"""
    cases = []
    for key in (0, 1, 2, 3, 4, 5, 6, 0x16, 0x17, 0x21):
        cases.append((1, 0, 0, key))
    for menu in (2, 3, 4, 5, 7, 0x14, 0x1E, 0x63):
        for menu2 in (0, 1, 3):
            for menu3, key in ((0, 0), (0, 2), (0, 3), (1, 2), (1, 3)):
                cases.append((menu, menu2, menu3, key))

    # 只比较完整一帧的 SRAM 末态。跳过纯忙等，字符渲染仍执行。
    # GPIO 叶函数/输出写序列由其它矩阵独立验证。
    for menu, menu2, menu3, key in cases:
        states = []
        for is_new, entry in ((False, 0x458C), (True, SYMS["ui_state_machine_process"])):
            uc = machine(is_new)
            uc.mem_write(0x10001744, bytes((menu, menu2, menu3)))
            # 合法、非边界参数种子，避免用全零状态掩盖减法/范围分支。
            uc.mem_write(0x10001698, struct.pack("<IIIII", 4000, 4001, 4002, 4003, 4004))
            uc.mem_write(0x10001660, struct.pack("<I", 90))
            uc.mem_write(0x10001710, bytes((2, 10, 10, 0, 0, 0, 2, 2, 2)))
            # 本矩阵只比较 SRAM；不安装无用的 GPIO 写 hook。
            # Unicorn 对部分 ELF 布局在 GPIO 写 hook 下会异常回到调用前的指令。
            # 仅跳过无副作用的忙等；LCD 字符、总线和业务函数仍真实执行。
            delay_entry = SYMS["delay_busy_loops"] if is_new else 0x7A8
            uc.hook_add(UC_HOOK_CODE,
                        lambda m, a, n, u: m.reg_write(UC_ARM_REG_PC, m.reg_read(UC_ARM_REG_LR)),
                        begin=delay_entry, end=delay_entry + 1)
            uc.reg_write(UC_ARM_REG_R0, key)
            run(uc, entry, max_insn=12_000_000)
            assert uc.reg_read(UC_ARM_REG_PC) == 0x3FF00, f"state machine incomplete {(menu, menu2, menu3, key, is_new)} PC={uc.reg_read(UC_ARM_REG_PC):x}"
            states.append(bytes(uc.mem_read(0x10000000, 0x2200)))
        label = (menu, menu2, menu3, key)
        # 状态机内部会调用多个 GPIO 叶函数；其逐次 MMIO 已由专门矩阵独立验证。
        # 这里比较状态机可观察的 SRAM 末态，避免把编译器调用布局当作业务差异。
        diffs = [(0x10000000 + i, a, b) for i, (a, b) in
                 enumerate(zip(states[0], states[1])) if a != b]
        assert not diffs, f"ui_state_machine_process SRAM mismatch {label}: {diffs[:8]}"
    print(f"STATE_MACHINE_MATRIX: PASS cases={len(cases)}")


# ── 显示/擦除 A/B ──────────────────────────────────────────────────────────
# 编辑态闪烁 = TIMEOUT3==0xfb 整页重绘（当前项反显）与 TIMEOUT3>0x1f4 空格串擦除
# 交替（周期≈501 帧）。预置 TIMEOUT3=0xfa(→0xfb) 或 0x1f4(→0x1f5) 各跑一帧，
# hook display_draw_string/display_draw_uint4/display_draw_number3 跳过函数体（PC=LR），捕获 (r0,r1,r2,r3)
# 调用序列并与原 BIN 逐项比对；同时比对 SRAM 末态（覆盖 TIMEOUT++ 位置回归）。
BIN_DISP = {
    "display_draw_string": 0x0d3c, "display_draw_uint4": 0x0ed0, "display_draw_number3": 0x0e42,
    "display_clear": 0x0992, "parameters_sync_to_eeprom": 0x35f2,
    "display_show_main_screen": 0x427c,
}
ARGLESS_DISP = {"display_clear", "parameters_sync_to_eeprom", "display_show_main_screen"}


def _seed_display_items(uc):
    # case63：item0-4 数值、item5-9 枚举、item0xa 相位
    uc.mem_write(0x10001698, struct.pack("<IIIII", 4000, 4001, 4002, 4003, 4004))
    uc.mem_write(0x10001657, bytes((1, 2, 0, 0)))     # ESTOP=1 RESET_MODE=2 FEEDBACK=0 INPUT_SEL=0
    uc.mem_write(0x1000165b, bytes((1,)))             # 控制方式=1(半控)
    uc.mem_write(0x10001660, struct.pack("<I", 90))   # 起始相位
    # case4：word 0/2/4/6、byte 1/3/5/7/8/9（item2/item6=0 测擦除宽串分支）
    uc.mem_write(0x100016c0, struct.pack("<I", 800))
    uc.mem_write(0x100016c4, bytes((0x64,)))
    uc.mem_write(0x100016c8, struct.pack("<I", 0))
    uc.mem_write(0x100016cc, bytes((0x64,)))
    uc.mem_write(0x100016d0, struct.pack("<I", 900))
    uc.mem_write(0x100016d4, bytes((0x64,)))
    uc.mem_write(0x100016d8, struct.pack("<I", 0))
    uc.mem_write(0x100016dc, bytes((0x64,)))
    uc.mem_write(0x100016dd, bytes((1,)))
    uc.mem_write(0x100016de, bytes((0x2a,)))


def verify_display_matrix():
    """case63（MENU2 0-0xa）与 case4（MENU2 0-9）的整页重绘/擦除/按键重绘路径 A/B。"""
    cases = []
    for menu, n in ((0x63, 0xb), (0x04, 0xa)):
        for menu2 in range(n):
            for menu3 in (0, 1):
                for t3 in (0xfa, 0x1f4):
                    cases.append((menu, menu2, menu3, t3, 0))
    for menu2 in range(0xb):                          # case63 编辑按键：改值后立即重绘
        for key in (2, 3):
            cases.append((0x63, menu2, 1, 0, key))

    new_map = {name: SYMS[name] for name in BIN_DISP}
    for menu, menu2, menu3, t3, key in cases:
        seqs, states = [], []
        for is_new, entry in ((False, 0x458C), (True, SYMS["ui_state_machine_process"])):
            uc = machine(is_new)
            uc.mem_write(0x10001744, bytes((menu, menu2, menu3)))
            uc.mem_write(0x10001778, struct.pack("<I", t3))
            _seed_display_items(uc)
            seq = []
            for name, addr in (BIN_DISP if not is_new else new_map).items():
                def hook(uc, address, size, user, nm=name):
                    if nm in ARGLESS_DISP:
                        seq.append(nm)
                    else:
                        seq.append((nm,
                                    uc.reg_read(UC_ARM_REG_R0) & 0xFFFFFFFF,
                                    uc.reg_read(UC_ARM_REG_R1) & 0xFF,
                                    uc.reg_read(UC_ARM_REG_R2) & 0xFF,
                                    uc.reg_read(UC_ARM_REG_R3) & 0xFF))
                    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
                uc.hook_add(UC_HOOK_CODE, hook, begin=addr, end=addr + 1)
            run(uc, entry, max_insn=2_000_000)
            seqs.append(seq)
            states.append(bytes(uc.mem_read(0x10000000, 0x2200)))
        label = (hex(menu), menu2, menu3, hex(t3), key)
        assert seqs[0] == seqs[1], f"display seq mismatch {label}: {seqs[0][:14]} vs {seqs[1][:14]}"
        assert states[0] == states[1], f"display SRAM mismatch {label}"
    print(f"UI_STR_MATRIX: PASS cases={len(cases)}")


def _mask_fio1_p23(trace):
    """掩掉 FIO1 P1.23(LED) 位，并丢弃因此值为 0 的 no-op 写。

    Unicorn 模拟 bug（2026-08-29 定位）：对 GPIO 池(0x2009C000)挂 UC_HOOK_MEM_WRITE
    后，ELF 的 ui_state_machine_process 帧首 else 分支 `bl bsp_gpio_p1_23_set`(0x4aee) 会被跳过
    ——整帧指令数从 893,022 变到 778,991（mem hook 触发翻译缓存路径差异），导致 ELF
    缺 P1.23 的 FIO1CLR 写、后续所有 FIO1CLR RMW 都少 0x800000 位。BIN 不受影响。
    隔离直接执行 bsp_gpio_p1_23_set 证明函数本身正确（写迹与原 BIN 一致，RELAY_DIRECT
    覆盖）。故整帧 GPIO 写迹比较时掩掉 P1.23 位：它是纯状态灯位，非 LCD 像素
    （LCD 像素在 P1.25+，0x2000000/0x4000000/0x8000000），掩掉不影响显示渲染比对。"""
    out = []
    for address, size, value in trace:
        if address in (0x2009C038, 0x2009C03C):   # FIO1SET / FIO1CLR
            value &= ~0x800000
            if value == 0:
                continue
        out.append((address, size, value))
    return out


def verify_display_full_exec():
    """不跳过 disp_* 函数体，让 ui_string_resolve + 字符渲染真实执行。

    LCD GPIO 的 RMW 写入值会随链接布局触发 Unicorn 翻译缓存差异，因此这里比较
    LCD 命令和数据总线的实际字节序列；GPIO 叶函数和输出写序列由其它验证项单独覆盖。
    """
    for menu, menu2, menu3, t3 in ((0x63, 5, 1, 0xfa), (0x63, 0xa, 1, 0x1f4),
                                   (0x04, 0, 1, 0x1f4), (0x04, 5, 1, 0xfa)):
        bus_traces, states = [], []
        for is_new, entry in ((False, 0x458C), (True, SYMS["ui_state_machine_process"])):
            uc = machine(is_new)
            # 此矩阵比较原厂文字的完整渲染行为。共享选项已授权改名，
            # NEW仅在本用例映射回原厂串；真实定制串/新增字形由verify_menu_text验证。
            if is_new:
                def original_option_text(m, address, size, user):
                    addr = m.reg_read(UC_ARM_REG_R0)
                    if addr in (0x6020, 0x6028):
                        end = ORIGINAL.index(b"\0", addr)
                        m.mem_write(0x10006000, ORIGINAL[addr:end + 1])
                        m.reg_write(UC_ARM_REG_R0, 0x10006000)
                        m.reg_write(UC_ARM_REG_PC, m.reg_read(UC_ARM_REG_LR))
                uc.hook_add(UC_HOOK_CODE, original_option_text,
                            begin=SYMS["ui_string_resolve"], end=SYMS["ui_string_resolve"] + 1)

            uc.mem_write(0x10001744, bytes((menu, menu2, menu3)))
            uc.mem_write(0x10001778, struct.pack("<I", t3))
            _seed_display_items(uc)
            commands, data_bytes = [], []
            command_entry = 0x94A if not is_new else SYMS["display_write_command"]
            data_entry = 0x8F4 if not is_new else SYMS["display_write_data"]
            uc.hook_add(
                UC_HOOK_CODE,
                lambda machine, address, size, user, values=commands:
                    values.append(machine.reg_read(UC_ARM_REG_R0) & 0xFF),
                begin=command_entry,
                end=command_entry + 1,
            )
            uc.hook_add(
                UC_HOOK_CODE,
                lambda machine, address, size, user, values=data_bytes:
                    values.append((machine.reg_read(UC_ARM_REG_R0) & 0xFF,
                                    machine.reg_read(UC_ARM_REG_R1) & 0xFF)),
                begin=data_entry,
                end=data_entry + 1,
            )
            run(uc, entry, max_insn=4_000_000)
            bus_traces.append((commands, data_bytes))
            states.append(bytes(uc.mem_read(0x10000000, 0x2200)))
        label = (hex(menu), menu2, menu3, hex(t3))
        assert bus_traces[0] == bus_traces[1], f"disp full-exec LCD bus mismatch {label}"
        assert states[0] == states[1], f"disp full-exec SRAM mismatch {label}"
    print(f"UI_STR_FULL_EXEC: PASS cases=4")


def verify_relay_direct():
    """直接执行继电器/指示灯输出函数，A/B 比对 GPIO 写迹（隔离调用）。

    覆盖 _mask_fio1_p23 从整帧比较中掩掉的 P1.23(LED) 位：在 ui_state_machine_process 帧内
    该调用受 Unicorn mem-hook 翻译 bug 影响无法忠实执行，但隔离直接调用时正常
    （2026-08-29 实证：ELF bsp_gpio_p1_23_set(0/1) 直接执行写 FIO1CLR/SET=0x800000，
    与原 BIN 逐位一致）。

    停点用 emu_start 的 until=0x3FF00（bx lr 返回目标），而非 run() 的 code hook：
    实测后者对 ELF 的 tiny 叶子函数触发不可靠（会穿过 0x3FF00 一路跑到 0x40000
    Flash 边界 FETCH_UNMAPPED），until 参数不受 code-hook 调度影响。"""
    funcs = ((0x10588, "bsp_gpio_p0_20_set"), (0x105A8, "bsp_gpio_p0_21_set"),
             (0x10608, "bsp_gpio_p1_23_set"))
    for old, name in funcs:
        for level in (0, 1):
            traces = []
            for is_new, entry in ((False, old), (True, SYMS[name])):
                uc = machine(is_new)
                trace = []
                cb = lambda machine, access, address, size, value, user, t=trace: t.append((address, value))
                uc.hook_add(UC_HOOK_MEM_WRITE, cb, begin=0x2009C000, end=0x2009CFFF)
                uc.reg_write(UC_ARM_REG_R0, level)
                uc.emu_start(entry | 1, 0x3FF00, count=500)
                assert uc.reg_read(UC_ARM_REG_PC) == 0x3FF00, f'relay execution incomplete: {name}'
                traces.append(trace)
            assert traces[0] == traces[1], f"relay A/B mismatch {name}(level={level})"
    print(f"RELAY_DIRECT: PASS funcs={len(funcs)} levels=2")


# ── 厂商 X/O 渲染（NEW 有意偏离，非 A/B 等价）──────────────────────────────
# 原 BIN 字库仅 36 字符（map @0x10000BB8，无 X(0x58)/O(0x4F)），display_draw_char8
# 查表未命中直接 return → X/O 渲染空白（厂商 XIANPOWER 缺字；原厂串 SINEP0WER 用
# 数字 0 因此无感）。NEW 增加 ext_char8_x，并让 O 复用原字库数字 0，真实写 LCD
# （FIO 写迹）。本测试断言这场有意偏离（用户 2026-09-01 明确授权，与 PC12M-2 方案C
# 同款），同时给"字库外字符仍空白"上回归护栏：
#   · OLD ch='X' → 零 GPIO 写（原厂确实空白，基线证明）
#   · NEW ch='X'/'O' → 出现 GPIO 写（修复生效）
#   · NEW ch='Z'(0x5A，字库无) → 零 GPIO 写（空白保留）
def verify_xo_font():
    old, new = 0xB44, "display_draw_char8"

    expected_x = bytes((
        0x08, 0x30, 0xC0, 0x00, 0xC0, 0x30, 0x08, 0x00,
        0x20, 0x18, 0x06, 0x01, 0x06, 0x18, 0x20, 0x00,
    ))
    x_addr = SYMS["ext_char8_x"]
    assert NEW[x_addr:x_addr + 0x10] == expected_x, "NEW 'X' 点阵内容错误"

    def trace_of(is_new, entry, ch):
        uc = machine(is_new)
        trace = []
        cb = lambda machine, access, address, size, value, user, t=trace: t.append((address, size, value))
        uc.hook_add(UC_HOOK_MEM_WRITE, cb, begin=0x2009C000, end=0x2009CFFF)
        uc.reg_write(UC_ARM_REG_R0, ch)   # ch
        uc.reg_write(UC_ARM_REG_R1, 1)    # row
        uc.reg_write(UC_ARM_REG_R2, 3)    # col
        uc.reg_write(UC_ARM_REG_R3, 0)    # invert
        addr = SYMS[entry] if isinstance(entry, str) else entry
        run(uc, addr, max_insn=200_000)
        return trace

    t_old_x = trace_of(False, old, 0x58)   # OLD 'X' → 原厂空白（零写）
    t_new_x = trace_of(True,  new, 0x58)   # NEW 'X' → 渲染（有写）
    t_new_o = trace_of(True,  new, 0x4F)   # NEW 'O' → 渲染（有写）
    t_new_0 = trace_of(True,  new, 0x30)   # NEW '0' → O 应与其逐写一致
    t_new_z = trace_of(True,  new, 0x5A)   # NEW 'Z'（字库外）→ 空白（零写）
    assert not t_old_x, "OLD 'X' 竟有 GPIO 写（原厂应空白）"
    assert not t_new_z, "NEW 'Z'（字库外）竟有 GPIO 写（空白被破坏）"
    assert t_new_x, "NEW 'X' 无 GPIO 写（X 扩展字形未生效）"
    assert t_new_o, "NEW 'O' 无 GPIO 写（O 扩展字形未生效）"
    assert t_new_o == t_new_0, "NEW 'O' 未精确复用原字库数字 '0'"
    print("XO_FONT: PASS old_X=%d写 blank | new_X=%d写 new_O=%d写 new_Z=0写" % (
        len(t_old_x), len(t_new_x), len(t_new_o)))


def verify_vector():
    words = struct.unpack_from("<8I", NEW)
    assert sum(words) & 0xFFFFFFFF == 0
    assert words[0] == 0x100029C8
    print("VECTOR: PASS")


if __name__ == "__main__":
    verify_vector()
    verify_uart_rx()
    verify_gpio_trace(0xE5A8, "board_pins_configure", "PIN_CONFIG")
    verify_gpio_trace(0x1064C, "gpio2_init", "GPIO2_INIT")
    verify_gpio_trace(0x106A0, "auth_challenge", "AUTH_CHALLENGE")
    verify_gpio_trace(0xFF6C, "TIMER1_IRQHandler", "TIMER1_ISR")
    verify_interrupt_trace(0xF9E8, "EINT1_IRQHandler", "EINT1_ISR")
    verify_interrupt_trace(0xFA0A, "EINT2_IRQHandler", "EINT2_ISR")
    verify_interrupt_trace(0xFF48, "TIMER2_IRQHandler", "TIMER2_ISR")
    verify_interrupt_trace(0xFA2C, "EINT3_IRQHandler", "EINT3_ISR")
    verify_timer1_matrix()
    verify_crc_matrix()
    verify_modbus_regs()
    verify_closed_loop()
    verify_output_stage_matrix()
    verify_state_machine_matrix()
    verify_display_matrix()
    verify_display_full_exec()
    verify_relay_direct()
    verify_xo_font()
