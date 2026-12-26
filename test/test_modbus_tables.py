# -*- coding: utf-8 -*-
"""检查 Modbus 保持寄存器读/写描述表与内存映射一致性。"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "support"))
import firmware_runner as fw


def parse_table(text, table_name):
    start = text.index(table_name)
    end = text.index("};", start)
    body = text[start:end]
    entries = {}
    for match in re.finditer(
        r"\[0x([0-9A-Fa-f]+)\]\s*=\s*\{\s*(?:&\s*)?(\w+)\s*,\s*"
        r"(PARAMETER_STORAGE_(?:BYTE|WORD)|0)\s*\}",
        body,
    ):
        entries[int(match.group(1), 16)] = (match.group(2), match.group(3))
    return entries


def main():
    text = (fw.FIRMWARE_DIR / "src" / "protocol" / "modbus_registers.c").read_text(encoding="utf-8")
    read_table = parse_table(text, "modbus_read_register_table")
    write_table = parse_table(text, "modbus_write_register_table")
    memory = fw.parse_memory_map()

    assert set(read_table) == set(range(0x3F)), f"read 表寄存器范围异常: {len(read_table)}"
    assert set(write_table) == set(range(0x3E)), f"write 表寄存器范围异常: {len(write_table)}"

    for table_name, table in (("read", read_table), ("write", write_table)):
        for reg, (symbol, storage) in table.items():
            if symbol == "0":
                continue
            assert symbol in memory, f"{table_name} 表符号不存在: {symbol}"
            kind, ctype, _ = memory[symbol]
            assert kind == "value"
            assert storage != "0", f"{table_name} reg {reg:#x}: 非空符号缺少存储宽度"
            expected_type = "uint32_t" if storage == "PARAMETER_STORAGE_WORD" else "uint8_t"
            assert ctype == expected_type, f"{table_name} reg {reg:#x}: {symbol} 宽度 {ctype}"

    for reg in sorted(set(read_table) & set(write_table)):
        r_symbol, r_storage = read_table[reg]
        w_symbol, w_storage = write_table[reg]
        if r_symbol == "0" or w_symbol == "0":
            continue
        assert r_storage == w_storage, f"reg {reg:#x} 读写位宽不一致"

    assert read_table[0x00][0] == "parameter_control_mode"
    assert read_table[0x2E][0] == "communication_slave_address"
    assert write_table[0x2F][0] == "communication_baud_index"
    print(f"modbus tables ok: read={len(read_table)} write={len(write_table)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
