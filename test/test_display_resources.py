# -*- coding: utf-8 -*-
"""检查显示字符串资源、英文翻译与中文 GBK 字符串池的一致性。"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "support"))
import firmware_runner as fw


def parse_ui_strings():
    text = (fw.FIRMWARE_DIR / "include" / "app" / "ui_strings.h").read_text(encoding="utf-8")
    return [
        (name, int(addr, 16))
        for name, addr in re.findall(r"#define\s+(UI_STR_[A-Z0-9_]+)\s+0x([0-9A-Fa-f]+)u", text)
    ]


def parse_english_table():
    text = (fw.FIRMWARE_DIR / "src" / "app" / "language_strings_en.c").read_text(encoding="utf-8")
    return [
        (int(addr, 16), text)
        for addr, text in re.findall(r"\{\s*0x([0-9A-Fa-f]+)\s*,\s*\"([^\"]*)\"\s*\}", text)
    ]


def c_string_bytes(expr):
    out = bytearray()
    index = 0
    while index < len(expr):
        if expr[index] == "\\" and expr[index + 1:index + 2] == "x":
            out.append(int(expr[index + 2:index + 4], 16))
            index += 4
        else:
            out.extend(expr[index].encode("latin1"))
            index += 1
    return bytes(out)


def parse_chinese_overrides():
    text = (fw.FIRMWARE_DIR / "generated" / "ui_strings_zh_gbk.c").read_text(encoding="utf-8")
    blob_src = re.search(r"ui_text_override_blob\[\]\s*=\s*(.*?);", text, re.S).group(1)
    blob = b"".join(c_string_bytes(x) for x in re.findall(r'"((?:[^"\\]|\\.)*)"', blob_src))
    table_src = re.search(r"ui_text_overrides\[\]\s*=\s*\{(.*?)\};", text, re.S).group(1)
    overrides = {}
    for addr, offset in re.findall(r"\{\s*0x([0-9A-Fa-f]+)\s*,\s*(\d+)\s*\}", table_src):
        offset = int(offset)
        end = blob.index(0, offset)
        overrides[int(addr, 16)] = blob[offset:end].decode("gbk")
    return overrides


def main():
    entries = parse_ui_strings()
    assert len(entries) >= 150, len(entries)
    names = [name for name, _ in entries]
    assert len(names) == len(set(names)), "UI_STR 宏名重复"
    addresses = {addr for _, addr in entries}

    english = parse_english_table()
    assert len(english) >= 160, len(english)
    english_map = dict(english)
    assert len(english_map) == len(english), "英文表地址重复"
    missing = sorted(addresses - set(english_map))
    assert not missing, f"缺少英文翻译的地址: {[hex(x) for x in missing[:5]]}"

    allowed_glyphs = set("0123456789%:. +IVUAWSBP-DCRc,M*FHTENOX/GJKLQY")
    for addr, text in english:
        assert len(text) <= 16, f"英文文本超过 16 列: {addr:#x} {text!r}"
        bad = set(text) - allowed_glyphs
        assert not bad, f"英文文本含不支持的字符: {addr:#x} {bad}"

    expected = {
        0x4384: "V OUT:        V ",
        0x47e8: "STOP  ",
        0x47fc: "CV  ",
        0x4804: "CC  ",
        0x6a78: "EVEN  ",
        0x6a88: "NONE  ",
        0x6b34: "SYNC CAL",
        0x7034: "9.AMIN LIM      ",
        0xffff0002: "SELECT LANGUAGE",
    }
    for addr, text in expected.items():
        assert english_map.get(addr) == text, (hex(addr), english_map.get(addr))

    overrides = parse_chinese_overrides()
    assert overrides[0x6B78] == "型号:PC6M-10"
    assert overrides[0x6B84] == "版本:V2.0"
    assert overrides[0x6B94] == "厂商:XIANPOWER"
    assert overrides[0x6BA4] == "电话:02984205750"
    assert overrides[0x6B34] == "同步校准"

    lcd = (fw.FIRMWARE_DIR / "src" / "drivers" / "lcd_resources.c").read_text(encoding="utf-8")
    assert 'ext_char8_map[] = "/GJKLQY"' in lcd
    for code in ("0xd3ef", "0xd1d4", "0xd4f1", "0xcec4", "0xcfd4", "0xcabe"):
        assert code in lcd, f"缺少语言页字形: {code}"
    generated = (fw.FIRMWARE_DIR / "generated" / "ui_strings_zh_gbk.c").read_text(
        encoding="utf-8"
    )
    assert r'"\xcf\xd4\xca\xbe\xd3\xef\xd1\xd4\xc9\xe8\xd6\xc3"' in generated
    assert r'"\x39\x2e\xcf\xd4\xca\xbe\xd3\xef\xd1\xd4\xc9\xe8\xd6\xc3  "' in generated
    print(f"display resources ok: ui_str={len(entries)} english={len(english)} overrides={len(overrides)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
