# -*- coding: utf-8 -*-
"""检查 Modbus 寄存器地址枚举、读写描述表与处理路径的一致性。"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "support"))
import firmware_runner as fw


def parse_register_addresses(text):
    addresses = {}
    for name, value in re.findall(r"(MODBUS_REG_\w+)\s*=\s*0x([0-9A-Fa-f]+)", text):
        address = int(value, 16)
        assert name not in addresses, f"重复的寄存器名称: {name}"
        addresses[name] = address
    values = list(addresses.values())
    assert len(set(values)) == len(values), "寄存器枚举地址重复"
    assert set(values) == set(range(1, 0x40)), f"寄存器枚举未完整覆盖 0x01-0x3F: {len(values)}"
    return addresses


def parse_named_constants(text, prefix):
    constants = {}
    for name, value in re.findall(rf"({prefix}\w*)\s*=\s*0x([0-9A-Fa-f]+)", text):
        assert name not in constants, f"重复常量名称: {name}"
        constants[name] = int(value, 16)
    return constants


def parse_table(text, table_name, addresses):
    start = text.index(table_name)
    end = text.index("};", start)
    body = text[start:end]
    assert not re.search(r"\[0x", body), f"{table_name} 仍含十六进制表下标"
    entries = {}
    for match in re.finditer(
        r"\[(MODBUS_REG_\w+)\s*-\s*1\]\s*=\s*\{\s*(?:&\s*)?(\w+)\s*,\s*"
        r"(PARAMETER_STORAGE_(?:BYTE|WORD)|0)\s*\}",
        body,
    ):
        name = match.group(1)
        assert name in addresses, f"{table_name} 使用了未定义寄存器: {name}"
        index = addresses[name] - 1
        assert index not in entries, f"{table_name} 表下标重复: {index:#x}"
        entries[index] = (match.group(2), match.group(3))
    return entries


def main():
    header_text = (fw.FIRMWARE_DIR / "include" / "protocol" / "modbus.h").read_text(encoding="utf-8")
    register_text = (fw.FIRMWARE_DIR / "src" / "protocol" / "modbus_registers.c").read_text(encoding="utf-8")
    server_text = (fw.FIRMWARE_DIR / "src" / "protocol" / "modbus_server.c").read_text(encoding="utf-8")
    single_write_text = (fw.FIRMWARE_DIR / "src" / "protocol" / "modbus_write_single.c").read_text(
        encoding="utf-8"
    )
    protocol_text = server_text + "\n" + single_write_text

    addresses = parse_register_addresses(header_text)
    functions = parse_named_constants(header_text, "MODBUS_FUNCTION_")
    exceptions = parse_named_constants(header_text, "MODBUS_EXCEPTION_")
    address_high = parse_named_constants(header_text, "MODBUS_REGISTER_ADDRESS_HIGH_BYTE")
    read_table = parse_table(register_text, "modbus_read_register_table", addresses)
    write_table = parse_table(register_text, "modbus_write_register_table", addresses)
    memory = fw.parse_memory_map()

    assert functions == {
        "MODBUS_FUNCTION_READ_HOLDING_REGISTERS": 0x03,
        "MODBUS_FUNCTION_WRITE_SINGLE_REGISTER": 0x06,
        "MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS": 0x10,
        "MODBUS_FUNCTION_EXCEPTION_FLAG": 0x80,
        "MODBUS_FUNCTION_READ_HOLDING_REGISTERS_EXCEPTION": 0x83,
        "MODBUS_FUNCTION_WRITE_SINGLE_REGISTER_EXCEPTION": 0x86,
        "MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS_EXCEPTION": 0x90,
    }
    for request_name, response_name in (
        (
            "MODBUS_FUNCTION_READ_HOLDING_REGISTERS",
            "MODBUS_FUNCTION_READ_HOLDING_REGISTERS_EXCEPTION",
        ),
        (
            "MODBUS_FUNCTION_WRITE_SINGLE_REGISTER",
            "MODBUS_FUNCTION_WRITE_SINGLE_REGISTER_EXCEPTION",
        ),
        (
            "MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS",
            "MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS_EXCEPTION",
        ),
    ):
        assert functions[response_name] == functions[request_name] | 0x80
    assert exceptions == {
        "MODBUS_EXCEPTION_ILLEGAL_FUNCTION": 0x01,
        "MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS": 0x02,
        "MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE": 0x03,
        "MODBUS_EXCEPTION_SLAVE_DEVICE_FAILURE": 0x04,
    }
    assert address_high == {"MODBUS_REGISTER_ADDRESS_HIGH_BYTE": 0x10}

    assert addresses["MODBUS_REG_VOLTAGE_CALIBRATION"] == 0x37
    assert addresses["MODBUS_REG_EMERGENCY_STOP"] == 0x38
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

    # 单寄存器写分支和地址上限检查必须使用寄存器枚举，禁止退回裸十六进制。
    assert not re.search(r"case\s+0x", protocol_text), "Modbus 处理文件仍含十六进制 case 标签"
    cases = re.findall(r"case\s+(MODBUS_REG_\w+):", protocol_text)
    assert len(cases) == len(set(cases)), "Modbus 处理文件存在重复 case 寄存器"
    for name in cases:
        assert name in addresses, f"Modbus 处理文件使用了未定义寄存器: {name}"
    assert "case MODBUS_REG_VOLTAGE_CALIBRATION:" in protocol_text
    assert "case MODBUS_REG_EMERGENCY_STOP:" in protocol_text
    assert "register_address > MODBUS_REG_OUTPUT_DIVISOR" in server_text
    assert "register_address > MODBUS_REG_START_PHASE" in server_text
    assert "modbus_transfer_count > MODBUS_READ_REGISTER_COUNT" in server_text
    assert "register_count > MODBUS_WRITE_REGISTER_COUNT" in server_text

    # 功能码、异常码与地址高字节不得退回裸十六进制。
    assert not re.search(r"(?:rx_frame|tx_frame)\[[12]\]\s*(?:==|!=|=)\s*0x", protocol_text)
    assert "rx_frame[1] + MODBUS_FUNCTION_EXCEPTION_FLAG" in protocol_text
    assert "0x80" not in protocol_text
    for name in list(functions) + list(exceptions):
        assert name in protocol_text, f"Modbus 处理文件未使用具名协议常量: {name}"
    assert "MODBUS_REGISTER_ADDRESS_HIGH_BYTE" in protocol_text

    print(
        f"modbus tables ok: regs={len(addresses)} read={len(read_table)} "
        f"write={len(write_table)} cases={len(cases)}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
