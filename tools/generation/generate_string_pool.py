# -*- coding: utf-8 -*-
"""生成 firmware/generated/ui_strings_zh_gbk.c。

内容：原固件 GBK 字符串池 blob、地址簇表、产品信息/菜单文字覆写表，
以及按原 Flash 地址解析字符串的 ui_string_resolve()。

生成结果须保持字节级稳定：修改生成脚本或输入后应重新生成并运行完整
双语专项与原始 BIN A/B 验证。
"""
import re, struct, sys, glob, os
from pathlib import Path

sys.stdout.reconfigure(encoding='utf-8')

ROOT = str(Path(__file__).resolve().parents[2])
BIN = open(ROOT + r"\LPC1765.bin", "rb").read()
FLASH_LEN = len(BIN)          # 0x40000 = 262144

SCAN_FILES = glob.glob(ROOT + r"\firmware\src\**\*.c", recursive=True)
# 生成产物 strpool.c 除外（避免重复扫描自身输出，尽管它不含 display_draw_string 调用）
SCAN_FILES = [f for f in SCAN_FILES if not f.endswith("modbus_server.c")]
# 08_modbus_dispatch.c（W1a 还原）纯 Modbus 数值路径，Agent1 已确认无 display_draw_string —— 排除减噪。

# ── 1. 地址清单 ───────────────────────────────────────────────
def addrs_from_src():
    """扫描每行 display_draw_string 第一实参。格式（实证）：
        0x754 / (int)0x4370 / 0x47dc + 0xc / 0x6514 - 0x3c / (int)0x4d9c + 0x10
      大小写混合（0x47dc vs 0x47F0）。只取行内第一个逗号前的第一实参，规避尾注释。"""
    found = set()
    for fp in SCAN_FILES:
        src = open(fp, "rb").read().decode("utf-8", errors="replace")
        for line in src.splitlines():
            # 同一行可有多个调用（07_state_machine.c 大量使用此形式）。
            for m in re.finditer(r'\bdisplay_draw_string\s*\(', line):
                first = line[m.end():].split(',', 1)[0]   # 该调用的第一实参
                if '/*' in first or '//' in first:
                    continue
                # 剥掉可选 cast，再提取 base 与可选 ± off。
                first = re.sub(r'^\s*\([A-Za-z_][A-Za-z0-9_ *]*\)\s*', '', first)
                n = re.match(r'0x([0-9a-fA-F]+)\s*(?:([+-])\s*0x([0-9a-fA-F]+))?', first)
                if not n:
                    continue
                base = int(n.group(1), 16)
                if n.group(2) and n.group(3):
                    off = int(n.group(3), 16)
                    base = base + off if n.group(2) == '+' else base - off
                found.add(base)
    return found

def addrs_from_display_header():
    """读取显示地址表，支持业务代码通过语义宏引用字符串。"""
    header = ROOT + r"\firmware\include\app\ui_strings.h"
    src = open(header, "rb").read().decode("utf-8", errors="replace")
    return {
        int(match.group(1), 16)
        for match in re.finditer(r"^#define\s+UI_STR_[A-Z0-9_]+\s+0x([0-9a-fA-F]+)u\s*$", src, re.MULTILINE)
    }

# W7b 修正后的真实单位字符地址（修正前 src 为误译 ASCII 值 0x56/0x41/0x25，扫描不到）
EXTRA = {0x7974, 0x7980, 0x86e0}   # 'V' 过压/欠压 · 'A' IF/CT 过载 · '%' 三相平衡

# ── 产品信息定制覆写（2026-09-01 用户要求）────────────────────────────
# case9 产品版本信息屏 4 行文本：地址保持原固件 flash 地址，ui_string_resolve 前置
# 查表返回定制串（GBK 字节）。原厂内容：型号:（原厂型号略） / 版本:V2.0.2016 /
# 厂商:SINEP0WER / 电话:18938061832。改这里并重新生成即可。
PRODUCT_INFO_OVERRIDES = {
    0x6b78: "型号:PC6M-10",
    0x6b84: "版本:V2.0",
    0x6b94: "厂商:XIANPOWER",
    0x6ba4: "电话:02984205750",
}

# 菜单显示定制（2026-11-13）：仅替换文字，保留编号、值列和单位列。
MENU_TEXT_OVERRIDES = {
    0x6020: ' 模选',
    0x6028: ' 解限',
    0x79b4: ' 瞬动',
    0x79bc: ' 保持',
    0x64ec: '6.同步参数校准  ',

    0x7034: "9.αmin限制:   度",
    0x70c0: "16αmax限制:   度",
    0x5b90: "11αmax限制:   度",
    0x7048: "10主从移相:   度",
    0x6b34: "同步校准",
    0x7998: " 远程",
    0x79a8: " 面板",
}
STRING_OVERRIDES = {**PRODUCT_INFO_OVERRIDES, **MENU_TEXT_OVERRIDES}

def addrs_final():
    raw = addrs_from_src() | addrs_from_display_header() | EXTRA
    # 过滤：仅保留 flash 字符串区（>=0x400，排除 0x25/0x41/0x56 误译残渣；<FLASH_LEN）
    out = {a for a in raw if 0x400 <= a < FLASH_LEN}
    return raw, out

raw, addrs = addrs_final()

# ── 2. 每地址串尾（读到 NUL 或 40 字节上限） ─────────────────
# 注意：end 必须**含结尾 NUL**（返回 NUL 的下一字节），否则单字符簇（如 0x86e0 '%%'）
#   在 blob 里缺尾 NUL → display_draw_string 读 '%%' 后会继续读到下一簇首字节，显示乱串。
#   len = end - start 即含 NUL 的字符串总长。
def str_end(a):
    n = 0
    while a + n < FLASH_LEN and n < 40:
        if BIN[a + n] == 0:
            return a + n + 1   # 含结尾 NUL
        n += 1
    return a + n

# ── 3. 聚类（升序，间隙>0x40 分簇） ──────────────────────────
addrs_sorted = sorted(addrs)
clusters = []
cur = [addrs_sorted[0], addrs_sorted[0]]
for a in addrs_sorted[1:]:
    if a - cur[1] > 0x40:
        clusters.append(cur)
        cur = [a, a]
    else:
        cur[1] = a
clusters.append(cur)

# ── 4. 每簇区间 [min_addr, max_end]，生成 blob ──────────────
def dword(addr):
    if addr + 4 > FLASH_LEN:
        return None
    return struct.unpack("<I", BIN[addr:addr + 4])[0]

blob = bytearray()
records = []          # (base, len, offset_in_blob)
for lo, hi in clusters:
    start = lo
    end = max(str_end(a) for a in addrs_sorted if lo <= a <= hi)
    if dword(start) is None:
        continue
    if start + 1 > end:
        continue
    off = len(blob)
    blob += BIN[start:end]
    records.append((start, end - start, off))

# ── 5. 写 strpool.c ──────────────────────────────────────────
def byt_str(data):
    return ''.join('%02x' % b for b in data)   # 交给 C 用 \x 前缀

csrc = []
csrc.append("/* 自动生成：tools/generation/generate_string_pool.py。请勿手工修改。")
csrc.append(" * GBK 字符串表 blob + 簇表 + ui_string_resolve。")
csrc.append(" * display_draw_string() 的字符串实参为原固件 Flash 地址；")
csrc.append(" * ui_string_resolve() 将 Flash 地址映射到本 blob 内偏移。")
csrc.append(" * 未命中（RAM/外设地址）原样返回。")
csrc.append(" * 产品信息与菜单文字覆写表保持原固件显示地址，用于界面文案定制。")
csrc.append(" * 见 STRING_OVERRIDES。 */")
csrc.append("#include <stdint.h>")
csrc.append("#include \"common/types.h\"")
csrc.append("#include \"app/ui_strings.h\"")
csrc.append("#include \"app/language.h\"")
csrc.append("")
csrc.append("typedef struct { uint32_t base; uint32_t len; const uint8_t *blob; } ui_gbk_cluster_t;")
csrc.append("")
# blob 用 \xNN 转义字符串字面量（GBK 双字节 0xA1-0xFF 均合法；每个 \x 恰 2 位，无贪婪歧义）
csrc.append("static const uint8_t ui_gbk_blob[%d + 1] =" % len(blob))
N = len(blob)
# 每行约 64 个 \xNN
lines = []
for i in range(0, N, 32):
    chunk = blob[i:i + 32]
    lines.append('  "' + ''.join('\\x%02x' % b for b in chunk) + '"')
if not lines:
    lines.append('  ""')
csrc.append("\n".join(lines) + ";")
csrc.append("")
csrc.append("static const ui_gbk_cluster_t ui_gbk_clusters[] = {")
for base, ln, off in records:
    csrc.append("  {%d, %d, ui_gbk_blob + %d}," % (base, ln, off))
csrc.append("};")
csrc.append("")

# 产品信息与菜单文字定制覆写段（ui_string_resolve 前置查表）
if STRING_OVERRIDES:
    ov_off = {}
    ovb = bytearray()
    for a in sorted(STRING_OVERRIDES):
        ov_off[a] = len(ovb)
        ovb += STRING_OVERRIDES[a].encode("gbk") + b"\x00"
    csrc.append("/* 产品信息与菜单文字定制覆写（GBK 字节）。")
    csrc.append(" * 地址保持原固件 Flash 地址，ui_string_resolve() 前置查表返回定制串；")
    csrc.append(" * 原厂内容仍在字符串池 blob 中保留（未使用）。 */")
    csrc.append("static const uint8_t ui_text_override_blob[] =")
    ovlines = []
    for a in sorted(STRING_OVERRIDES):
        chunk = STRING_OVERRIDES[a].encode("gbk") + b"\x00"
        ovlines.append('  "' + "".join("\\x%02x" % b for b in chunk) +
                       '" /* %s */' % STRING_OVERRIDES[a])
    csrc.append("\n".join(ovlines) + ";")
    csrc.append("")
    csrc.append("typedef struct { uint32_t addr; uint32_t off; } ui_text_override_t;")
    csrc.append("static const ui_text_override_t ui_text_overrides[] = {")
    csrc.append("  " + ", ".join("{ 0x%04x, %d }" % (a, ov_off[a])
                                 for a in sorted(STRING_OVERRIDES)) + "};")
    csrc.append("")
    csrc.append("")

csrc.append("uint32_t ui_string_resolve(uint32_t addr)")
csrc.append("{")
csrc.append("  uint32_t i;")
csrc.append("  uint32_t mapped = addr;")
csrc.append("  static const uint8_t menu_language[] = \"\\x39\\x2e\\xd3\\xef\\xd1\\xd4\\xd1\\xa1\\xd4\\xf1      \";")
csrc.append("  static const uint8_t language_title[] = \"\\xd1\\xa1\\xd4\\xf1\\xd3\\xef\\xd1\\xd4\";")
csrc.append("  static const uint8_t language_zh[] = \"\\x31\\x2e\\xd6\\xd0\\xce\\xc4\";")
csrc.append("  static const uint8_t language_en[] = \"2.ENGLISH\";")
csrc.append("  if (addr == UI_TEXT_MENU_LANGUAGE) mapped = (uint32_t)menu_language;")
csrc.append("  else if (addr == UI_TEXT_LANGUAGE_TITLE) mapped = (uint32_t)language_title;")
csrc.append("  else if (addr == UI_TEXT_LANGUAGE_ZH) mapped = (uint32_t)language_zh;")
csrc.append("  else if (addr == UI_TEXT_LANGUAGE_EN) mapped = (uint32_t)language_en;")
csrc.append("  for (i = 0; i < sizeof(ui_gbk_clusters) / sizeof(ui_gbk_clusters[0]); i++) {")
csrc.append("    if (addr >= ui_gbk_clusters[i].base && addr < ui_gbk_clusters[i].base + ui_gbk_clusters[i].len)")
csrc.append("      mapped = (uint32_t)(ui_gbk_clusters[i].blob + (addr - ui_gbk_clusters[i].base));")
csrc.append("  }")
if STRING_OVERRIDES:
    csrc.append("  for (i = 0; i < sizeof(ui_text_overrides) / sizeof(ui_text_overrides[0]); i++) {")
    csrc.append("    if (addr == ui_text_overrides[i].addr)")
    csrc.append("      mapped = (uint32_t)(ui_text_override_blob + ui_text_overrides[i].off);")
    csrc.append("  }")
csrc.append("  return ui_language_translate(addr, mapped);")
csrc.append("}")
csrc.append("")

open(ROOT + r"\firmware\generated\ui_strings_zh_gbk.c", "w", encoding="utf-8").write("\n".join(csrc))

# ── 6. 报告 + 校验 ───────────────────────────────────────────
OUT = []
OUT.append("地址清单：raw=%d （含 EXTRA），有效=%d（>=0x400 & <FLASH_LEN）" % (len(raw), len(addrs)))
OUT.append("聚类：%d 簇" % len(clusters))
OUT.append("blob：%d 字节" % len(blob))
OUT.append("")
OUT.append("簇明细（base / len / blob偏移）：")
for base, ln, off in records:
    OUT.append("  0x%04X  len=%3d  blob+0x%04X  首字节=0x%02X"
               % (base, ln, off, BIN[base]))
OUT.append("")
OUT.append("地址→映射校验（ui_string_resolve 语义 = 返回 blob 内偏移）：")
dmap = {}
for base, ln, off in records:
    for a in addrs_sorted:
        if base <= a < base + ln:
            dmap.setdefault(a, off + (a - base))
for a in addrs_sorted:
    hit = dmap.get(a)
    if hit is not None:
        # 能读到的字符串（读 NUL 或 16 字节；blob 边界保护）
        s = []
        for i in range(16):
            if hit + i >= len(blob):
                break
            b = blob[hit + i]
            if b == 0:
                break
            s.append(b)
        tail = ''.join('%02X ' % b for b in s[:8])
        OUT.append("  0x%04X → blob+0x%04X  [%s]" % (a, hit, tail.strip()))
    else:
        OUT.append("  0x%04X → 未命中簇!?" % a)
open(ROOT + r"\evidence\reverse\reports\_strpool_report.txt", "w", encoding="utf-8").write("\n".join(OUT))

print("done: %d addrs, %d clusters, blob %d bytes, strpool.c + _strpool_report.txt written"
      % (len(addrs), len(records), len(blob)))