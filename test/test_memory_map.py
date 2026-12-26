# -*- coding: utf-8 -*-
"""检查内存映射表与 EEPROM 参数描述表的一致性。"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "support"))
import firmware_runner as fw


def main():
    memory = fw.parse_memory_map()
    assert len(memory) >= 500, f"内存映射条目过少: {len(memory)}"

    expected = {
        "parameter_control_mode": ("uint8_t", 0x10001634),
        "parameter_voltage_range": ("uint32_t", 0x1000163C),
        "parameter_current_range": ("uint32_t", 0x10001638),
        "parameter_start_phase": ("uint32_t", 0x10001660),
        "output_fault_flags": ("uint32_t", 0x10001624),
        "system_access_granted": ("uint32_t", 0x1000172C),
        "watchdog_timeout_count": ("uint32_t", 0x10002134),
        "ui_item_index": ("uint8_t", 0x10001745),
        "pid_accumulator": ("uint32_t", 0x10002120),
    }
    for name, (ctype, addr) in expected.items():
        assert name in memory, f"映射缺少 {name}"
        got_kind, got_type, got_addr = memory[name]
        assert (got_kind, got_type, got_addr) == ("value", ctype, addr), (name, memory[name])

    header = (fw.FIRMWARE_DIR / "include" / "app" / "parameters.h").read_text(encoding="utf-8")
    register_names = {
        name: int(value, 0)
        for name, value in re.findall(
            r"^\s*(EEPROM_REG_\w+)\s*=\s*(0x[0-9A-Fa-f]+|\d+),?", header, re.M
        )
    }
    text = (fw.FIRMWARE_DIR / "src" / "app" / "parameters.c").read_text(encoding="utf-8")
    start = text.index("eeprom_parameter_table[]")
    end = text.index("};", start)
    table_text = text[start:end]
    entries = []
    for match in re.finditer(
        r"\{\s*&\s*(\w+)\s*,\s*&\s*(\w+)\s*,\s*"
        r"(EEPROM_REG_\w+|0x[0-9A-Fa-f]+|\d+)\s*,\s*"
        r"(PARAMETER_STORAGE_(?:BYTE|WORD))\s*\}",
        table_text,
    ):
        register = match.group(3)
        register_value = register_names[register] if register in register_names else int(register, 0)
        entries.append((match.group(1), match.group(2), register_value, match.group(4)))
    assert len(entries) == 61, f"EEPROM 参数表条目数: {len(entries)}"

    used_registers = {}
    word_count = 0
    for live, shadow, reg, storage in entries:
        width = 32 if storage == "PARAMETER_STORAGE_WORD" else 8
        word_count += width == 32
        for symbol in (live, shadow):
            assert symbol in memory, f"参数表符号不存在: {symbol}"
            kind, ctype, _ = memory[symbol]
            assert kind == "value", f"参数表符号不是值宏: {symbol}"
            expected_type = "uint32_t" if width == 32 else "uint8_t"
            assert ctype == expected_type, f"{symbol} 宽度应为 {expected_type}，实际 {ctype}"
        regs = [reg, reg + 1] if width == 32 else [reg]
        for register in regs:
            assert register not in used_registers, f"EEPROM 寄存器冲突: {register:#x}"
            used_registers[register] = live
    assert word_count == 26, word_count
    print(f"memory map ok: entries={len(memory)} params={len(entries)} regs={len(used_registers)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
