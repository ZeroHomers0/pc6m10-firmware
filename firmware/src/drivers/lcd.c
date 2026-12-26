/* 12864 LCD 驱动：总线时序、字符/数字渲染和整屏显示。 */

#include <stdbool.h>
#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "system/system.h"
#include "bsp/gpio.h"
#include "drivers/lcd.h"
#include "app/ui_strings.h"

/* LCD 背光控制线：on<1 关闭，否则开启。 */

void lcd_backlight_set(int on) {
  if (on < 1) {
    FIO1->CLR = FIO1->CLR | 0x1000000;
  } else {
    FIO1->SET = FIO1->SET | 0x1000000;
  }
  return;
}

/* 写一个字节到数据线 DB0-7（P1.0-7），按位 SET/CLR */
void lcd_write_data_byte(uint32_t byte_value) {
  if ((byte_value & 0x80) == 0) {
    FIO1->CLR = FIO1->CLR | 0x8000;
  } else {
    FIO1->SET = FIO1->SET | 0x8000;
  }
  if ((byte_value & 0x40) == 0) {
    FIO1->CLR = FIO1->CLR | 0x4000;
  } else {
    FIO1->SET = FIO1->SET | 0x4000;
  }
  if ((byte_value & 0x20) == 0) {
    FIO1->CLR = FIO1->CLR | 0x400;
  } else {
    FIO1->SET = FIO1->SET | 0x400;
  }
  if ((byte_value & 0x10) == 0) {
    FIO1->CLR = FIO1->CLR | 0x200;
  } else {
    FIO1->SET = FIO1->SET | 0x200;
  }
  if ((byte_value & 8) == 0) {
    FIO1->CLR = FIO1->CLR | 0x100;
  } else {
    FIO1->SET = FIO1->SET | 0x100;
  }
  if ((byte_value & 4) == 0) {
    FIO1->CLR = FIO1->CLR | 0x10;
  } else {
    FIO1->SET = FIO1->SET | 0x10;
  }
  if ((byte_value & 2) == 0) {
    FIO1->CLR = FIO1->CLR | 2;
  } else {
    FIO1->SET = FIO1->SET | 2;
  }
  if ((byte_value & 1) == 0) {
    FIO1->CLR = FIO1->CLR | 1;
  } else {
    FIO1->SET = FIO1->SET | 1;
  }
  return;
}

/* 写显示数据（RS=1，P1.27）：invert 非 0 时按位取反发送；
 * 时序为 Setup → 数据总线写入 → E 脉冲锁存。 */
void display_write_data(uint32_t byte_value, int invert) {
  FIO1->SET = FIO1->SET | 0x8000000; /* P1.27 RS=1（数据模式） */
  delay_busy_loops(1);
  if (invert == 0) {
    lcd_write_data_byte(byte_value);
  } else {
    lcd_write_data_byte(byte_value ^ 0xff);
  }
  delay_busy_loops(1);
  FIO1->SET = FIO1->SET | 0x10000000; /* P1.28 E=1 */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | 0x10000000; /* P1.28 E=0 */
  delay_busy_loops(1);
  return;
}

/* 写显示命令（RS=0，P1.27）。 */
void display_write_command(uint32_t cmd) {
  FIO1->CLR = FIO1->CLR | 0x8000000; /* P1.27 RS=0（命令模式） */
  delay_busy_loops(1);
  lcd_write_data_byte(cmd);
  delay_busy_loops(1);
  FIO1->SET = FIO1->SET | 0x10000000; /* E=1 */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | 0x10000000; /* E=0 */
  delay_busy_loops(1);
  return;
}

/* 清屏：上下两半各 8 页，每页 64 字节写 0 */
void display_clear(void) {
  uint8_t column;
  uint8_t page;

  FIO1->SET = FIO1->SET | 0x4000000; /* CS1=1（上半屏） */
  FIO1->CLR = FIO1->CLR | 0x2000000; /* CS2=0 */
  delay_busy_loops(10);
  display_write_command(0xc0); /* 起始行=0 */
  for (page = 0; page < 8; page = page + 1) {
    display_write_command(page + 0xb8); /* 页 0..7 */
    for (column = 0; column < 0x40; column = column + 1) {
      display_write_data(0, 0);
    }
  }
  FIO1->CLR = FIO1->CLR | 0x4000000;
  FIO1->SET = FIO1->SET | 0x2000000;
  delay_busy_loops(10);
  display_write_command(0xc0);
  for (page = 0; page < 8; page = page + 1) {
    display_write_command(page + 0xb8);
    for (column = 0; column < 0x40; column = column + 1) {
      display_write_data(0, 0);
    }
  }
  return;
}

/* P1 口 GPIO 初始化 + LCD 上电初始化序列
 * P1.0-7(DB)+P1.24-28(控制) 置输出；然后 CS 切换 +
 * display_write_command+display_write_command 开显示 */
void lcd_gpio_init(void) {
  FIO1->DIR = FIO1->DIR | 0x8000000;  /* FIODIR bit27 */
  FIO1->DIR = FIO1->DIR | 0x10000000; /* bit28 */
  FIO1->DIR = FIO1->DIR | 0x4000000;  /* bit26 */
  FIO1->DIR = FIO1->DIR | 0x2000000;  /* bit25 */
  FIO1->DIR = FIO1->DIR | 1;          /* bit0 DB0 */
  FIO1->DIR = FIO1->DIR | 2;          /* bit1 */
  FIO1->DIR = FIO1->DIR | 0x10;       /* bit4 */
  FIO1->DIR = FIO1->DIR | 0x100;      /* bit8 */
  FIO1->DIR = FIO1->DIR | 0x200;      /* bit9 */
  FIO1->DIR = FIO1->DIR | 0x400;      /* bit10 */
  FIO1->DIR = FIO1->DIR | 0x4000;     /* bit14 */
  FIO1->DIR = FIO1->DIR | 0x8000;     /* bit15 */
  FIO1->DIR = FIO1->DIR | 0x1000000;  /* bit24 */
  FIO1->CLR = FIO1->CLR | 0x1000000;  /* RES=0 */
  FIO1->CLR = FIO1->CLR | 0x8000000;  /* R/W=0 */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | 0x10000000; /* E=0 */
  delay_busy_loops(1);
  FIO1->SET = FIO1->SET | 0x4000000;
  FIO1->CLR = FIO1->CLR | 0x2000000;
  delay_busy_loops(1);
  display_write_command(0xc0);
  display_write_command(0x3f); /* DISPLAY ON */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | 0x4000000;
  FIO1->SET = FIO1->SET | 0x2000000;
  delay_busy_loops(1);
  display_write_command(0xc0);
  display_write_command(0x3f);
  delay_busy_loops(1);
  display_clear();
  return;
}

/* ==================== 字符渲染 ==================== */

/* 菜单扩展 16x16 宋体点阵；SimSun 16px，列优先，上下两页。 */
static const uint8_t menu_gbk_glyphs[11][32] = {
    {0x00, 0x08, 0x08, 0x89, 0xca, 0x28, 0x98, 0x00, 0x00, 0xff, 0x20,
     0x40, 0x80, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01, 0x00, 0xff, 0x01,
     0x06, 0x00, 0x00, 0xff, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00}, /* 补 */
    {0x00, 0x80, 0x60, 0xf8, 0x47, 0x30, 0x12, 0x94, 0x90, 0x9f, 0x90,
     0x94, 0x12, 0x50, 0x30, 0x00, 0x01, 0x00, 0x00, 0xff, 0x00, 0x44,
     0xe4, 0x54, 0x4c, 0x44, 0x44, 0x54, 0x64, 0xc4, 0x00, 0x00}, /* 偿 */
    {0x02, 0x02, 0xe2, 0x22, 0x22, 0xf2, 0x2e, 0x22, 0x22, 0xe2, 0x22,
     0x22, 0xe2, 0x02, 0x02, 0x00, 0x00, 0x00, 0xff, 0x40, 0x40, 0x7f,
     0x49, 0x49, 0x49, 0x7f, 0x40, 0x40, 0xff, 0x00, 0x00, 0x00}, /* 面 */
    {0x40, 0x40, 0x42, 0xcc, 0x00, 0x20, 0x22, 0xe2, 0x22, 0x22, 0xe2,
     0x22, 0x22, 0x20, 0x00, 0x00, 0x00, 0x80, 0x40, 0x3f, 0x40, 0xa0,
     0x98, 0x87, 0x80, 0x80, 0x9f, 0xa0, 0xa0, 0xbc, 0x80, 0x00}, /* 远 */
    {0x00, 0x00, 0xfe, 0x02, 0x12, 0x92, 0x92, 0x92, 0x92, 0x92, 0x92,
     0x12, 0x02, 0xfe, 0x00, 0x00, 0x00, 0x00, 0xff, 0x00, 0x00, 0x1f,
     0x08, 0x08, 0x08, 0x08, 0x1f, 0x40, 0x80, 0x7f, 0x00, 0x00}, /* 同 */
    {0x40, 0x40, 0x40, 0x7c, 0x40, 0x40, 0x40, 0xff, 0x44, 0x44, 0x44,
     0x44, 0x44, 0x40, 0x40, 0x00, 0x80, 0x90, 0x88, 0x46, 0x40, 0x40,
     0x20, 0x2f, 0x10, 0x10, 0x08, 0x04, 0x02, 0x00, 0x00, 0x00}, /* 步 */
    {0xfc, 0x24, 0x24, 0xfc, 0x80, 0x62, 0xaa, 0x32, 0x22, 0x26, 0x29,
     0x21, 0xb1, 0x2d, 0x60, 0x00, 0x3f, 0x11, 0x11, 0x3f, 0x88, 0x44,
     0x2b, 0x12, 0x0e, 0x00, 0x1a, 0x12, 0xff, 0x12, 0x12, 0x00}, /* 瞬 */
    {0x20, 0x10, 0xec, 0x27, 0xf4, 0x2c, 0xe0, 0x00, 0x22, 0x92, 0x0e,
     0xd2, 0x22, 0x1e, 0x00, 0x00, 0x80, 0x60, 0x1f, 0x09, 0x3f, 0x89,
     0xff, 0x00, 0x0a, 0x09, 0x09, 0xff, 0x09, 0x09, 0x08, 0x00}, /* 解 */
    {0x20, 0x20, 0x20, 0xff, 0x20, 0x20, 0x20, 0x10, 0x4c, 0x8b, 0x08,
     0x08, 0x08, 0xf8, 0x00, 0x00, 0x10, 0x30, 0x10, 0x0f, 0x08, 0x08,
     0x00, 0x10, 0x10, 0x09, 0x44, 0x82, 0x40, 0x3f, 0x00, 0x00}, /* 均 */
    {0x40, 0x40, 0x42, 0xcc, 0x00, 0x50, 0x4e, 0xc8, 0x48, 0x7f, 0xc8,
     0x48, 0x48, 0x40, 0x00, 0x00, 0x00, 0x40, 0x20, 0x1f, 0x20, 0x50,
     0x4c, 0x43, 0x40, 0x40, 0x4f, 0x50, 0x50, 0x5c, 0x40, 0x00}, /* 选 */
    {0x10, 0x10, 0x10, 0xff, 0x10, 0x10, 0x40, 0x48, 0x48, 0x48, 0x7f,
     0x48, 0xc8, 0x48, 0x40, 0x00, 0x04, 0x44, 0x82, 0x7f, 0x01, 0x00,
     0x02, 0x02, 0x0a, 0x12, 0x42, 0x82, 0x7f, 0x02, 0x02, 0x00}, /* 持 */
};

static const unsigned char ext_char8_x[0x10] = {
    /* 'X' 上页（行3-7，两斜线收敛） */ 0x08,
    0x30,
    0xC0,
    0x00,
    0xC0,
    0x30,
    0x08,
    0x00,
    /* 'X' 下页（行8中心相交，行9-13发散） */ 0x20,
    0x18,
    0x06,
    0x01,
    0x06,
    0x18,
    0x20,
    0x00,
};

/* 英文界面补充字形：ASCII 紧凑字库缺少 / G J K L Q Y，因此在此补充；
 * O 复用数字 0，X 使用上面的专用点阵。点阵格式为 8 列 × 2 页，每字 0x10 字节。 */
static const unsigned char ext_char8_map[] = "/GJKLQY";
static const unsigned char ext_char8_font[][0x10] = {
    {0x00, 0x00, 0x00, 0x80, 0x60, 0x10, 0x08, 0x00, 0x00, 0x0c, 0x03, 0x00, 0x00, 0x00, 0x00,
     0x00}, /* 斜杠 / 字形 */
    {0xf0, 0x18, 0x08, 0x08, 0x18, 0x10, 0x00, 0x00, 0x1f, 0x30, 0x20, 0x21, 0x31, 0x1f, 0x00,
     0x00}, /* G */
    {0x00, 0x08, 0x08, 0xf8, 0x08, 0x08, 0x00, 0x00, 0x18, 0x20, 0x20, 0x1f, 0x00, 0x00, 0x00,
     0x00}, /* J */
    {0xf8, 0xc0, 0x20, 0x30, 0x18, 0x08, 0x00, 0x00, 0x3f, 0x20, 0x01, 0x02, 0x2c, 0x30, 0x20,
     0x00}, /* K */
    {0xf8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x20, 0x20, 0x20, 0x20, 0x30, 0x00,
     0x00}, /* L */
    {0xf0, 0x18, 0x08, 0x08, 0x18, 0xf0, 0x00, 0x00, 0x1f, 0x30, 0x20, 0x24, 0x18, 0x3f, 0x20,
     0x00}, /* Q */
    {0x08, 0x18, 0x60, 0x80, 0x68, 0x18, 0x08, 0x00, 0x00, 0x00, 0x20, 0x3f, 0x20, 0x00, 0x00,
     0x00}, /* Y */
};

/* 语言选择页新增汉字：语 言 择 文；选 已在 menu_gbk_glyphs 内。 */
static const uint16_t language_gbk_codes[] = {0xd3ef, 0xd1d4, 0xd4f1, 0xcec4};
static const uint8_t language_gbk_glyphs[][0x20] = {
    {0x42, 0xcc, 0x00, 0x00, 0x82, 0x92, 0x92, 0xf2, 0x9e, 0x92, 0x92,
     0xf2, 0x82, 0x80, 0x00, 0x00, 0x00, 0x7f, 0x20, 0x10, 0x00, 0xfc,
     0x44, 0x44, 0x44, 0x44, 0x44, 0xfc, 0x00, 0x00, 0x00, 0x00}, /* 语 */
    {0x04, 0x24, 0x24, 0x24, 0x24, 0x25, 0x26, 0x24, 0x24, 0x24, 0x24,
     0x24, 0x04, 0x04, 0x00, 0x00, 0x00, 0xf9, 0x49, 0x49, 0x49, 0x49,
     0x49, 0x49, 0x49, 0x49, 0x49, 0xf9, 0x00, 0x00, 0x00, 0x00}, /* 言 */
    {0x10, 0xff, 0x10, 0x00, 0x82, 0x86, 0x4a, 0x52, 0xa2, 0x52, 0x4a,
     0x86, 0x80, 0x80, 0x00, 0x00, 0x82, 0x7f, 0x01, 0x00, 0x10, 0x12,
     0x12, 0x12, 0xff, 0x12, 0x12, 0x12, 0x10, 0x00, 0x00, 0x00}, /* 择 */
    {0x08, 0x08, 0x38, 0xc8, 0x08, 0x09, 0x0e, 0x08, 0x08, 0xc8, 0x38,
     0x08, 0x08, 0x08, 0x00, 0x00, 0x80, 0x40, 0x40, 0x20, 0x11, 0x0a,
     0x04, 0x0a, 0x11, 0x20, 0x40, 0x40, 0x80, 0x80, 0x00, 0x00}, /* 文 */
};

/* 扩展字符点阵：α、min、max 下标及补充标点，上下两页占满 16 行。 */
static const uint8_t menu_ascii_codes[] = {0x6d, 0x69, 0x6e, 0x61, 0x78, 0x80,
                                           0x81, 0x82, 0x83, 0x84, 0x85};
static const uint8_t menu_ascii_glyphs[11][16] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7c, 0x08, 0x7c, 0x08, 0x7c, 0x00, 0x00,
     0x00}, /* m */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x74, 0x40, 0x00, 0x00, 0x00,
     0x00}, /* i */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x08, 0x08, 0x08, 0x70, 0x00, 0x00,
     0x00}, /* n */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x54, 0x54, 0x54, 0x78, 0x00, 0x00,
     0x00}, /* a */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48, 0x30, 0x00, 0x30, 0x48, 0x00, 0x00,
     0x00}, /* x */
    {0xe0, 0xf8, 0xfc, 0x1e, 0x03, 0x01, 0x01, 0x02, 0x07, 0x1f, 0x7f, 0x70, 0xc0, 0x80, 0x80,
     0xc0}, /* alpha left */
    {0x06, 0x38, 0xf0, 0xfe, 0x7e, 0x02, 0x00, 0x00, 0x70, 0x3e, 0x1f, 0x3f, 0xe0, 0xc0, 0x60,
     0x00}, /* alpha right */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7c, 0x08, 0x7c, 0x08, 0x7c, 0x00, 0x50,
     0x74}, /* min left */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x78, 0x08, 0x08, 0x08, 0x70,
     0x00}, /* min right */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7c, 0x08, 0x7c, 0x08, 0x7c, 0x20, 0x54,
     0x54}, /* max left */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x54, 0x78, 0x48, 0x30, 0x00, 0x30, 0x48,
     0x00}, /* max right */
};

void display_draw_char8(uint32_t character, char row, uint32_t column, uint32_t invert) {
  uint32_t bit_index;
  uint32_t glyph_index;
  uint32_t glyph_base;

  glyph_index = 0;
  if (character == 0x4f) { /* 'O' 复用数字 0 的字形索引。 */
    glyph_index = 0;
    glyph_base = lcd_ascii_font;
  } else if (character == 0x58) { /* 'X' 使用扩展字形表。 */
    glyph_index = 0;
    glyph_base = (uint32_t)ext_char8_x;
  } else if (character == 0x6d || character == 0x69 || character == 0x6e || character == 0x61 ||
             character == 0x78 || (character >= 0x80 && character <= 0x85)) {
    while (menu_ascii_codes[glyph_index] != character)
      glyph_index++;
    glyph_base = (uint32_t)menu_ascii_glyphs;
  } else {
    for (glyph_index = 0; glyph_index < sizeof(ext_char8_map) - 1U; ++glyph_index) {
      if (ext_char8_map[glyph_index] == character) {
        glyph_base = (uint32_t)ext_char8_font;
        goto glyph8_found;
      }
    }
    glyph_index = 0;
    while (true) {
      if (0x23 < glyph_index) {
        return;
      }
      if (*(volatile uint8_t *)(lcd_ascii_map + glyph_index) == character)
        break;
      glyph_index = glyph_index + 1 & 0xff;
    }
    glyph_base = lcd_ascii_font;
  }
glyph8_found:
  if ((int)column < 8) {
    FIO1->CLR = FIO1->CLR | 0x4000000;
    FIO1->SET = FIO1->SET | 0x2000000;
  } else {
    FIO1->SET = FIO1->SET | 0x4000000;
    FIO1->CLR = FIO1->CLR | 0x2000000;
    column = column - 8 & 0xff;
  }
  delay_busy_loops(10);
  display_write_command(0xc0);
  display_write_command(row * '\x02' + -0x48); /* 页 = 行×2 - 0x48 */
  for (bit_index = 0; bit_index < 8; bit_index = bit_index + 1 & 0xff) {
    display_write_command(column * 8 + 0x40 + bit_index & 0xff); /* 列地址 */
    display_write_data(*(volatile uint8_t *)(glyph_base + glyph_index * 0x10 + bit_index), invert);
  }
  display_write_command(row * '\x02' + -0x47); /* 下一行 */
  for (bit_index = 0; bit_index < 8; bit_index = bit_index + 1 & 0xff) {
    display_write_command(column * 8 + 0x40 + bit_index & 0xff);
    display_write_data(*(volatile uint8_t *)(glyph_base + glyph_index * 0x10 + bit_index + 8),
                       invert);
  }
  return;
}

/* 渲染 16×16 全角汉字：按区位码查字库并逐列输出上下两页点阵。 */
void display_draw_char16(uint32_t gb_hi, uint32_t gb_lo, char row, int column, uint32_t invert) {
  uint32_t col2;
  uint32_t glyph_base = lcd_gbk_font;
  uint32_t bit_index;
  uint32_t glyph_index;

  glyph_index = 0;
  col2 = (column - (column >> 0x1f) & 0x1ffU) >> 1;
  /* 语言选择页新增汉字及其映射。 */
  static const uint16_t menu_gbk_codes[] = {0xb2b9, 0xb3a5, 0xc3e6, 0xd4b6, 0xcdac, 0xb2bd,
                                            0xcbb2, 0xbde2, 0xbef9, 0xd1a1, 0xb3d6};
  uint32_t code = (gb_hi << 8) | gb_lo;
  uint32_t ext_index;
  for (ext_index = 0; ext_index < 11; ext_index++) {
    if (menu_gbk_codes[ext_index] == code)
      break;
  }
  if (ext_index < 11) {
    glyph_index = ext_index;
    glyph_base = (uint32_t)menu_gbk_glyphs;
  } else {
    for (ext_index = 0; ext_index < sizeof(language_gbk_codes) / sizeof(language_gbk_codes[0]);
         ext_index++) {
      if (language_gbk_codes[ext_index] == code)
        break;
    }
    if (ext_index < sizeof(language_gbk_codes) / sizeof(language_gbk_codes[0])) {
      glyph_index = ext_index;
      glyph_base = (uint32_t)language_gbk_glyphs;
    } else
      while (true) {
        if (0x8e < glyph_index) {
          return;
        }
        if ((*(volatile uint8_t *)(lcd_gbk_map + glyph_index * 2) == gb_hi) &&
            (*(volatile uint8_t *)(lcd_gbk_map + glyph_index * 2 + 1) == gb_lo))
          break;
        glyph_index = glyph_index + 1 & 0xff;
      }
  }
  if (col2 < 4) {
    FIO1->CLR = FIO1->CLR | 0x4000000;
    FIO1->SET = FIO1->SET | 0x2000000;
  } else {
    FIO1->SET = FIO1->SET | 0x4000000;
    FIO1->CLR = FIO1->CLR | 0x2000000;
    col2 = col2 - 4 & 0xff;
  }
  delay_busy_loops(10);
  display_write_command(0xc0);
  display_write_command(row * '\x02' + -0x48);
  for (bit_index = 0; bit_index < 0x10; bit_index = bit_index + 1 & 0xff) {
    display_write_command(col2 * 0x10 + 0x40 + bit_index & 0xff);
    display_write_data(*(volatile uint8_t *)(glyph_base + glyph_index * 0x20 + bit_index), invert);
  }
  display_write_command(row * '\x02' + -0x47);
  for (bit_index = 0; bit_index < 0x10; bit_index = bit_index + 1 & 0xff) {
    display_write_command(col2 * 0x10 + 0x40 + bit_index & 0xff);
    display_write_data(*(volatile uint8_t *)(glyph_base + glyph_index * 0x20 + bit_index + 0x10),
                       invert);
  }
  return;
}

/* 字符串渲染：逐字符处理，字节 < 0xA1 按 8×8 半角 ASCII 渲染，
 * 字节 >= 0xA1 按 16×16 全角 GBK 双字节渲染。
 * string_address 通过 ui_string_resolve 解析为当前语言字符串指针；
 * 无法映射的地址原样返回。 */
void display_draw_string(int string_address, uint32_t row, uint32_t column, uint32_t invert) {
  uint32_t i;

  string_address = (int)ui_string_resolve((uint32_t)string_address);
  for (i = 0; (i < 0x10 && (*(volatile char *)(string_address + i) != '\0')); i = i + 1 & 0xff) {
    /* GBK α=A6 C1；全高字形与紧凑下标总宽保持4个半角列。 */
    if (*(volatile uint8_t *)(string_address + i) == 0xa6 &&
        *(volatile uint8_t *)(string_address + i + 1) == 0xc1) {
      display_draw_char8(0x80, row, column, invert);
      display_draw_char8(0x81, row, column + 1, invert);
      column = column + 2;
      i = i + 1;
      /* 已授权菜单中的 min/max 紧凑下标，3个字母共占16像素。 */
      if (*(volatile uint8_t *)(string_address + i + 1) == 'm' &&
          ((*(volatile uint8_t *)(string_address + i + 2) == 'i' &&
            *(volatile uint8_t *)(string_address + i + 3) == 'n') ||
           (*(volatile uint8_t *)(string_address + i + 2) == 'a' &&
            *(volatile uint8_t *)(string_address + i + 3) == 'x'))) {
        uint32_t base = *(volatile uint8_t *)(string_address + i + 2) == 'i' ? 0x82 : 0x84;
        display_draw_char8(base, row, column, invert);
        display_draw_char8(base + 1, row, column + 1, invert);
        column = column + 2;
        i = i + 3;
      }
    } else if (*(volatile uint8_t *)(string_address + i) < 0xa1) {
      display_draw_char8(*(volatile uint8_t *)(string_address + i), row, column, invert);
      column = column + 1;
    } else {
      display_draw_char16(*(volatile uint8_t *)(string_address + i),
                          *(volatile uint8_t *)(string_address + i + 1), row, column, invert);
      column = column + 2;
      i = i + 1 & 0xff;
    }
    column = column & 0xff;
  }
  return;
}

/* ==================== 数字/数值格式化 ==================== */

/* 单个数字 0..9 渲染 */
void display_draw_digit(uint32_t digit, uint32_t row, uint32_t column, uint32_t invert) {
  switch (digit) {
  case 0:
    display_draw_char8(0x30, row, column, invert);
    break;
  case 1:
    display_draw_char8(0x31, row, column, invert);
    break;
  case 2:
    display_draw_char8(0x32, row, column, invert);
    break;
  case 3:
    display_draw_char8(0x33, row, column, invert);
    break;
  case 4:
    display_draw_char8(0x34, row, column, invert);
    break;
  case 5:
    display_draw_char8(0x35, row, column, invert);
    break;
  case 6:
    display_draw_char8(0x36, row, column, invert);
    break;
  case 7:
    display_draw_char8(0x37, row, column, invert);
    break;
  case 8:
    display_draw_char8(0x38, row, column, invert);
    break;
  case 9:
    display_draw_char8(0x39, row, column, invert);
  }
  return;
}

/* 3 位数字（前置空格补齐） */
void display_draw_number3(int value, uint32_t row, int column, uint32_t invert) {
  if (value < 100) {
    display_draw_char8(0x20, row, column, invert);
  } else {
    display_draw_digit(value / 100 & 0xff, row, column, invert);
  }
  if (value < 10) {
    display_draw_char8(0x20, row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 10) % 10 & 0xff, row, column + 1U & 0xff, invert);
  }
  display_draw_digit(value % 10 & 0xff, row, column + 2U & 0xff, invert);
  return;
}

/* 4 位数字（前置空格补齐） */
void display_draw_uint4(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 1000) {
    display_draw_char8(0x20, row, column, invert);
  } else {
    display_draw_digit(value / 1000 & 0xff, row, column, invert);
  }
  if (value < 100) {
    display_draw_char8(0x20, row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 1U & 0xff, invert);
  }
  if (value < 10) {
    display_draw_char8(0x20, row, column + 2U & 0xff, invert);
  } else {
    display_draw_digit((value / 10) % 10, row, column + 2U & 0xff, invert);
  }
  display_draw_digit(value % 10, row, column + 3U & 0xff, invert);
  return;
}

/* 5 位数字 */
void display_draw_uint5(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 10000) {
    display_draw_char8(0x20, row, column, invert);
  } else {
    display_draw_digit(value / 10000 & 0xff, row, column, invert);
  }
  if (value < 1000) {
    display_draw_char8(0x20, row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 1000) % 10, row, column + 1U & 0xff, invert);
  }
  if (value < 100) {
    display_draw_char8(0x20, row, column + 2U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 2U & 0xff, invert);
  }
  if (value < 10) {
    display_draw_char8(0x20, row, column + 3U & 0xff, invert);
  } else {
    display_draw_digit((value / 10) % 10, row, column + 3U & 0xff, invert);
  }
  display_draw_digit(value % 10, row, column + 4U & 0xff, invert);
  return;
}

/* 6 位数字 */
void display_draw_uint6(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (lcd_max_decimal_divisor - 1 < value) {
    display_draw_digit(value / lcd_max_decimal_divisor & 0xff, row, column, invert);
  } else {
    display_draw_char8(0x20, row, column, invert);
  }
  if (value < 10000) {
    display_draw_char8(0x20, row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 10000) % 10, row, column + 1U & 0xff, invert);
  }
  if (value < 1000) {
    display_draw_char8(0x20, row, column + 2U & 0xff, invert);
  } else {
    display_draw_digit((value / 1000) % 10, row, column + 2U & 0xff, invert);
  }
  if (value < 100) {
    display_draw_char8(0x20, row, column + 3U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 3U & 0xff, invert);
  }
  if (value < 10) {
    display_draw_char8(0x20, row, column + 4U & 0xff, invert);
  } else {
    display_draw_digit((value / 10) % 10, row, column + 4U & 0xff, invert);
  }
  display_draw_digit(value % 10, row, column + 5U & 0xff, invert);
  return;
}

/* 有符号角度显示（±XX，主从偏移 100±60°）
 * angle<100 → '-' + (100-angle)；angle>=100 → '+'（0 时不显示符号）+ (angle-100) */
void display_draw_signed_angle(int angle, uint32_t row, int column, uint32_t invert) {
  uint32_t magnitude;

  if (angle < 100) {
    display_draw_char8(0x2d, row, column, invert); /* '-' */
    magnitude = 100U - angle & 0xff;
    if (magnitude < 10) {
      display_draw_char8(0x20, row, column + 1U & 0xff, invert);
    } else {
      display_draw_digit((magnitude / 10) % 10, row, column + 1U & 0xff, invert);
    }
    display_draw_digit(magnitude % 10, row, column + 2U & 0xff, invert);
  } else {
    magnitude = angle - 100U & 0xff;
    if (magnitude == 0) {
      display_draw_char8(0x20, row, column, invert);
    } else {
      display_draw_char8(0x2b, row, column, invert); /* '+' */
    }
    if (magnitude < 10) {
      display_draw_char8(0x20, row, column + 1U & 0xff, invert);
    } else {
      display_draw_digit((magnitude / 10) % 10, row, column + 1U & 0xff, invert);
    }
    display_draw_digit(magnitude % 10, row, column + 2U & 0xff, invert);
  }
  return;
}

/* 偏移量显示 */
void display_draw_offset(uint32_t offset, uint32_t row, int column, uint32_t invert) {
  if (offset < 0x148) {
    display_draw_char8(0x2b, row, column, invert); /* '+' */
    offset = 0x148 - offset;
    if (offset < 100) {
      display_draw_char8(0x20, row, column + 1U & 0xff, invert);
    } else {
      display_draw_digit(offset / 100 & 0xff, row, column + 1U & 0xff, invert);
    }
    if (offset < 10) {
      display_draw_char8(0x20, row, column + 2U & 0xff, invert);
    } else {
      display_draw_digit((offset / 10) % 10, row, column + 2U & 0xff, invert);
    }
    display_draw_digit(offset % 10, row, column + 3U & 0xff, invert);
  } else {
    offset = offset - 0x148;
    if (offset == 0) {
      display_draw_char8(0x20, row, column, invert);
    } else {
      display_draw_char8(0x2d, row, column, invert); /* '-' */
    }
    if (offset < 100) {
      display_draw_char8(0x20, row, column + 1U & 0xff, invert);
    } else {
      display_draw_digit(offset / 100 & 0xff, row, column + 1U & 0xff, invert);
    }
    if (offset < 10) {
      display_draw_char8(0x20, row, column + 2U & 0xff, invert);
    } else {
      display_draw_digit((offset / 10) % 10, row, column + 2U & 0xff, invert);
    }
    display_draw_digit(offset % 10, row, column + 3U & 0xff, invert);
  }
  return;
}

/* 2 位数字 */
void display_draw_uint2(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 10) {
    display_draw_char8(0x20, row, column, invert);
  } else {
    display_draw_digit(value / 10 & 0xff, row, column, invert);
  }
  display_draw_digit(value % 10, row, column + 1U & 0xff, invert);
  return;
}

/* 固定 1 位小数（4 位整数 + '.' + 1 位小数），如 XX.X */
void display_draw_fixed_1dec(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 1000) {
    display_draw_char8(0x20, row, column, invert);
  } else {
    display_draw_digit(value / 1000 & 0xff, row, column, invert);
  }
  if (value < 100) {
    display_draw_char8(0x20, row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 1U & 0xff, invert);
  }
  display_draw_digit((value / 10) % 10, row, column + 2U & 0xff, invert);
  display_draw_char8(0x2e, row, column + 3U & 0xff, invert); /* '.' */
  display_draw_digit(value % 10, row, column + 4U & 0xff, invert);
  return;
}

/* 1 位小数（2 位整数 + '.' + 1 位小数） */
void display_draw_decimal1(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 100) {
    display_draw_char8(0x20, row, column, invert);
  } else {
    display_draw_digit(value / 100 & 0xff, row, column, invert);
  }
  display_draw_digit((value / 10) % 10, row, column + 1U & 0xff, invert);
  display_draw_char8(0x2e, row, column + 2U & 0xff, invert); /* '.' */
  display_draw_digit(value % 10, row, column + 3U & 0xff, invert);
  return;
}

/* ==================== 整屏渲染 ==================== */

/* 开机运行画面（4 行运行参数/状态；文本由显示地址表映射）
 * 右上角显示增益档位值（gain_sel 对应增益，cfg_1710 组）；底部运行状态/子状态文字 */
void display_show_main_screen(void) {
  display_draw_string(UI_STR_SPLASH_LINE_1, 0, 0, 0);
  display_draw_string(UI_STR_SPLASH_LINE_2, 1, 0, 0);
  display_draw_string(UI_STR_SPLASH_LINE_3, 2, 0, 0);
  display_draw_string(UI_STR_SPLASH_LINE_4, 3, 0, 0);
  if (lcd_source_mode == '\0') {
    display_draw_fixed_1dec(lcd_source_value, 0, 9, 0); /* 顶层运行模式参数。 */
  }
  if (lcd_source_mode == '\x01') {
    display_draw_fixed_1dec(lcd_source_value_alt_a, 0, 9, 0);
  }
  if (lcd_source_mode == '\x02') {
    display_draw_fixed_1dec(lcd_source_value_alt_b, 0, 9, 0);
  }
  display_draw_uint4(lcd_output_value_a, 1, 9, 0);
  display_draw_uint4(lcd_output_value_b, 2, 9, 0);
  if (lcd_display_selection == 0) {
    if (parameter_output_mode == '\0') {
      display_draw_string(UI_STR_STATUS_RUNNING, 3, 10, 0);
    }
    if (parameter_output_mode == '\x01') {
      display_draw_string(UI_STR_STATUS_OUTPUT_DISABLED, 3, 10, 0);
    }
  } else {
    display_draw_string(UI_STR_STATUS_FAULT, 3, 10, 0);
  }
  if (parameter_control_mode == '\0') {
    display_draw_string(UI_STR_CONTROL_MODE_VOLTAGE, 3, 0, 0);
  }
  if (parameter_control_mode == '\x01') {
    display_draw_string(UI_STR_CONTROL_MODE_CURRENT, 3, 0, 0);
  }
  if (parameter_control_mode == '\x02') {
    display_draw_string(UI_STR_CONTROL_MODE_MANUAL, 3, 0, 0);
  }
  return;
}

/* 静态信息屏（4 行静态文字，如版本信息页） */
void display_show_static_screen(void) {
  display_clear();
  display_draw_string(UI_STR_STATIC_PAGE_TITLE, 0, 0, 1);
  display_draw_string(UI_STR_STATIC_PAGE_LINE_2, 1, 0, 0);
  display_draw_string(UI_STR_STATIC_PAGE_LINE_3, 2, 0, 0);
  display_draw_string(UI_STR_STATIC_PAGE_LINE_4, 3, 0, 0);
  return;
}

/* 显示标定屏：输出 4 行标定值和当前光标行反显。 */
void display_show_calibration_screen(void) {
  display_draw_string(UI_STR_CALIBRATION_PAGE_TITLE, 0, 0, 0);
  display_draw_string(UI_STR_CALIBRATION_PAGE_LINE_2, 1, 0, 0);
  display_draw_string(UI_STR_CALIBRATION_PAGE_LINE_3, 2, 0, 0);
  display_draw_string(UI_STR_CALIBRATION_PAGE_LINE_4, 3, 0, 0);
  if (lcd_calibration_cursor == '\0') {
    display_draw_uint4(lcd_calibration_value_1, 0, 0xb, 1); /* 当前光标所在行反显。 */
  } else {
    display_draw_uint4(lcd_calibration_value_1, 0, 0xb, 0);
  }
  if (lcd_calibration_cursor == '\x01') {
    display_draw_uint4(lcd_calibration_value_2, 1, 0xb, 1);
  } else {
    display_draw_uint4(lcd_calibration_value_2, 1, 0xb, 0);
  }
  if (lcd_calibration_cursor == '\x02') {
    display_draw_uint4(lcd_calibration_value_3, 2, 0xb, 1);
  } else {
    display_draw_uint4(lcd_calibration_value_3, 2, 0xb, 0);
  }
  if (lcd_calibration_cursor == '\x03') {
    display_draw_uint4(lcd_calibration_value_4, 3, 0xb, 1);
  } else {
    display_draw_uint4(lcd_calibration_value_4, 3, 0xb, 0);
  }
  return;
}
