# -*- coding: utf-8 -*-
"""双语菜单：字符串映射、字形覆盖与语言菜单执行级契约。

语言选择放在“基本参数”第 9 项（原手动平衡入口，原 BIN 的 UP 钳位使其不可达）。
本测试不比较该授权差异与原 BIN；其余中文显示仍由现有 A/B 套件覆盖。
"""
import os
import re
import struct
import sys
from pathlib import Path

try:
    sys.stdout.reconfigure(encoding="utf-8")
except Exception:
    pass

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "verification"))

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1

import verify_firmware_equivalence as ver
from verify_firmware_equivalence import machine, run, SYMS

RETURN = 0x3FF00
LANGUAGE_RAM = 0x2007C000
SCREEN_ITEM = 0x10001744
IDLE_TICKS = 0x10001764


def english_entries():
    src = (ROOT / "firmware/src/app/language_strings_en.c").read_text(encoding="utf-8")
    return [(int(a, 16), t) for a, t in re.findall(r'\{\s*0x([0-9a-fA-F]+)\s*,\s*"([^"]*)"\s*\}', src)]


def display_addresses():
    hdr = (ROOT / "firmware/include/app/ui_strings.h").read_text(encoding="utf-8")
    return [(n, int(a, 16)) for n, a in
            re.findall(r"#define\s+(UI_STR_[A-Z0-9_]+)\s+0x([0-9a-fA-F]+)u", hdr)]


def c_bytes(expr):
    """解析 C 字符串字面量中的 \\xNN 与普通字符。"""
    out = bytearray()
    i = 0
    while i < len(expr):
        if expr[i] == "\\" and i + 1 < len(expr) and expr[i + 1] == "x":
            out.append(int(expr[i + 2:i + 4], 16))
            i += 4
        else:
            out.extend(expr[i].encode("latin1"))
            i += 1
    return bytes(out)


def chinese_overrides():
    src = (ROOT / "firmware/generated/ui_strings_zh_gbk.c").read_text(encoding="utf-8")
    blob_src = re.search(r"ui_text_override_blob\[\]\s*=\s*(.*?);", src, re.S).group(1)
    blob = b"".join(c_bytes(x) for x in re.findall(r'"((?:[^"\\]|\\.)*)"', blob_src))
    table = re.search(r"ui_text_overrides\[\]\s*=\s*\{(.*?)\};", src, re.S).group(1)
    overrides = {}
    for a, off in re.findall(r"\{\s*0x([0-9a-fA-F]+)\s*,\s*(\d+)\s*\}", table):
        end = blob.index(0, int(off))
        overrides[int(a, 16)] = blob[int(off):end]
    return overrides


def call_strpool(uc, addr, language):
    uc.mem_write(LANGUAGE_RAM, bytes((language, 0, 0, 0)))
    uc.reg_write(UC_ARM_REG_R0, addr)
    uc.reg_write(UC_ARM_REG_LR, RETURN)
    run(uc, SYMS["ui_string_resolve"], max_insn=200000)
    ptr = uc.reg_read(UC_ARM_REG_R0)
    return bytes(uc.mem_read(ptr, 32)).split(b"\0")[0]


def check_strings():
    entries = english_entries()
    assert entries, "English table is empty"
    by_addr = dict(entries)
    original_glyphs = set("0123456789%:. +IVUAWSBP-DCRc,M*FHTEN")
    extended_glyphs = set("OX/GJKLQY")
    for addr, text in entries:
        assert len(text) <= 16, f"English text too wide at 0x{addr:04x}: {len(text)} {text!r}"
        bad = set(text) - original_glyphs - extended_glyphs
        assert not bad, f"English text uses unsupported glyphs at 0x{addr:04x}: {sorted(bad)}"
    missing = [(n, a) for n, a in display_addresses() if a not in by_addr]
    assert not missing, f"visible strings missing translations: {missing[:8]}"
    for addr in (0xffff0001, 0xffff0002, 0xffff0003, 0xffff0004):
        assert addr in by_addr, f"language UI translation missing 0x{addr:08x}"
    expected = {
        0x4384: "V OUT:        V ", 0x65bc: "1.OVP:         V",
        0x47e8: "STOP  ", 0x47f0: "RUN   ",
        0x6a78: "EVEN  ", 0x6a88: "NONE  ",
        0x4d9c: "  PWD: ------   ", 0x4dc8: "  PWD: ------   ",
        0x64ec: "6.SYNC CAL      ", 0x6b34: "SYNC CAL",
        0x7034: "9.AMIN LIM      ", 0x7048: "10.PH SFT:      ",
        0x70c0: "16.AMAX LIM     ", 0x7998: "  REM",
        0x79a8: "  PAN", 0x79b4: "  JOG", 0x79bc: " HOLD",
        0x5b90: "11.AMAX LIM     ", 0x6020: " MODE", 0x6028: " FREE",
        0xffff0001: "9.LANGUAGE      ", 0xffff0002: "SELECT LANGUAGE",
        0xffff0003: "1.CHINESE", 0xffff0004: "2.ENGLISH",
    }
    for addr, text in expected.items():
        assert by_addr[addr] == text, f"translation mismatch 0x{addr:04x}"

    display = (ROOT / "firmware/src/drivers/lcd.c").read_text(encoding="utf-8")
    assert 'ext_char8_map[] = "/GJKLQY"' in display
    for code in ("0xd3ef", "0xd1d4", "0xd4f1", "0xcec4"):
        assert code in display, f"language glyph missing: {code}"
    state = (ROOT / "firmware/src/app/ui_state_machine.c").read_text(encoding="utf-8")
    assert re.search(r"if\s*\(\s*ui_item_index\s*>\s*8\s*\)\s*ui_item_index\s*=\s*8\s*;", state)
    assert "UI_SCREEN_LANGUAGE" in state
    assert "ui_language_save(UI_LANGUAGE_CHINESE);" in state
    assert "app/language.h" in (ROOT / "firmware/src/app/main.c").read_text(encoding="utf-8")
    return entries


def check_execution(entries):
    uc = machine(True)
    # 英文：每一条都必须由 ui_string_resolve 返回表中的精确字节串。
    for addr, text in entries:
        got = call_strpool(uc, addr, 1)
        assert got == text.encode("ascii"), f"English execution mismatch 0x{addr:04x}: {got!r} != {text!r}"

    # 中文：抽样覆盖普通簇、菜单覆写、产品信息与语言页专用串。
    overrides = chinese_overrides()
    original = (ROOT / "LPC1765.bin").read_bytes()
    def original_text(addr):
        end = original.index(0, addr)
        return original[addr:end]
    samples = {
        0x6488: original_text(0x6488),
        0x64ec: overrides[0x64ec],
        0x6b78: overrides[0x6b78],
        0x5b90: overrides[0x5b90],
        0x7034: overrides[0x7034],
        0x7998: overrides[0x7998],
        0xffff0001: "9.语言选择      ".encode("gbk"),
        0xffff0002: "选择语言".encode("gbk"),
        0xffff0003: "1.中文".encode("gbk"),
        0xffff0004: b"2.ENGLISH",
    }
    for addr, expected in samples.items():
        got = call_strpool(uc, addr, 0)
        assert got == expected, f"Chinese execution mismatch 0x{addr:04x}: {got!r} != {expected!r}"
    return uc


def check_english_display_layout(uc):
    fault_rows = (0xa164, 0xa178, 0xa578, 0xa590, 0xa5a4, 0xa5b8,
                  0xa5cc, 0xa5e0, 0xa5f4, 0xa608, 0xa61c, 0xa630,
                  0xa644, 0xa658, 0xa66c)
    for addr in fault_rows:
        text = call_strpool(uc, addr, 1)
        assert len(text) == 16, f"Fault row leaves stale LCD columns: {addr:#x}"

    row = bytearray(call_strpool(uc, 0x4d6c, 1))
    assert len(row) == 16
    row[3:8] = b"12345"
    row[10:12] = b"59"
    assert row == b"   12345H 59M   ", row


def state_machine_call(screen, item, key, language, record_i2c=False):
    uc = machine(True)
    uc.mem_write(LANGUAGE_RAM, bytes((language, 0, 0, 0)))
    i2c = []

    def skip(m, address, size, user):
        if record_i2c and address == SYMS["i2c_write_reg"]:
            i2c.append((m.reg_read(UC_ARM_REG_R0), m.reg_read(UC_ARM_REG_R1)))
        m.reg_write(UC_ARM_REG_PC, m.reg_read(UC_ARM_REG_LR))

    for name in ("display_draw_string", "display_clear", "i2c_write_reg"):
        if name in SYMS:
            a = SYMS[name]
            uc.hook_add(UC_HOOK_CODE, skip, begin=a, end=a + 1)
    uc.mem_write(SCREEN_ITEM, bytes((screen, item, 0, 0)))
    uc.mem_write(IDLE_TICKS, b"\0" * 4)
    uc.reg_write(UC_ARM_REG_R0, key)
    uc.reg_write(UC_ARM_REG_LR, RETURN)
    run(uc, SYMS["ui_state_machine_process"], max_insn=2_000_000)
    return (uc.mem_read(SCREEN_ITEM, 2)[0], uc.mem_read(SCREEN_ITEM, 2)[1],
            uc.mem_read(LANGUAGE_RAM, 1)[0], i2c)


def check_menu_execution():
    # UP/DOWN 在中文/英文两项间切换，不改变当前生效语言。
    assert state_machine_call(0x0D, 0, 3, 0)[:3] == (0x0D, 1, 0)
    assert state_machine_call(0x0D, 1, 2, 1)[:3] == (0x0D, 0, 1)
    # SET 保存到 EEPROM 0xff，然后返回基本参数第 9 项。
    screen, item, lang, i2c = state_machine_call(0x0D, 1, 1, 0, record_i2c=True)
    assert (screen, item, lang) == (2, 8, 1), (screen, item, lang)
    assert i2c and i2c[0] == (1, 0xff), i2c
    screen, item, lang, i2c = state_machine_call(0x0D, 0, 1, 1, record_i2c=True)
    assert (screen, item, lang) == (2, 8, 0), (screen, item, lang)
    assert i2c and i2c[0] == (0, 0xff), i2c
    # 第 9 项进入语言页时预选当前语言。
    assert state_machine_call(2, 8, 1, 0)[:3] == (0x0D, 0, 0)
    assert state_machine_call(2, 8, 1, 1)[:3] == (0x0D, 1, 1)


def main():
    entries = check_strings()
    check_english_display_layout(check_execution(entries))
    check_menu_execution()
    print(f"BILINGUAL_UI: PASS translations={len(entries)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
