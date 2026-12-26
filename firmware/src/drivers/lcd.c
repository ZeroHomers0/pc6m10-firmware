/* 12864 LCD 文本与数值绘制。 */

#include <stdbool.h>
#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "system/system.h"
#include "bsp/gpio.h"
#include "bsp/board_pins.h"
#include "drivers/lcd.h"
#include "app/ui_strings.h"
#include "lcd_resources.h"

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
    FIO1->CLR = FIO1->CLR | LCD_FIO1_CS1_MASK;
    FIO1->SET = FIO1->SET | LCD_FIO1_CS2_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_CS1_MASK;
    FIO1->CLR = FIO1->CLR | LCD_FIO1_CS2_MASK;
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
    FIO1->CLR = FIO1->CLR | LCD_FIO1_CS1_MASK;
    FIO1->SET = FIO1->SET | LCD_FIO1_CS2_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_CS1_MASK;
    FIO1->CLR = FIO1->CLR | LCD_FIO1_CS2_MASK;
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
  if (digit > 9) {
    return;
  }
  display_draw_char8('0' + digit, row, column, invert);
}

/* 3 位数字（前置空格补齐） */
void display_draw_number3(int value, uint32_t row, int column, uint32_t invert) {
  if (value < 100) {
    display_draw_char8(' ', row, column, invert);
  } else {
    display_draw_digit(value / 100 & 0xff, row, column, invert);
  }
  if (value < 10) {
    display_draw_char8(' ', row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 10) % 10 & 0xff, row, column + 1U & 0xff, invert);
  }
  display_draw_digit(value % 10 & 0xff, row, column + 2U & 0xff, invert);
  return;
}

/* 4 位数字（前置空格补齐） */
void display_draw_uint4(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 1000) {
    display_draw_char8(' ', row, column, invert);
  } else {
    display_draw_digit(value / 1000 & 0xff, row, column, invert);
  }
  if (value < 100) {
    display_draw_char8(' ', row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 1U & 0xff, invert);
  }
  if (value < 10) {
    display_draw_char8(' ', row, column + 2U & 0xff, invert);
  } else {
    display_draw_digit((value / 10) % 10, row, column + 2U & 0xff, invert);
  }
  display_draw_digit(value % 10, row, column + 3U & 0xff, invert);
  return;
}

/* 5 位数字 */
void display_draw_uint5(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 10000) {
    display_draw_char8(' ', row, column, invert);
  } else {
    display_draw_digit(value / 10000 & 0xff, row, column, invert);
  }
  if (value < 1000) {
    display_draw_char8(' ', row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 1000) % 10, row, column + 1U & 0xff, invert);
  }
  if (value < 100) {
    display_draw_char8(' ', row, column + 2U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 2U & 0xff, invert);
  }
  if (value < 10) {
    display_draw_char8(' ', row, column + 3U & 0xff, invert);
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
    display_draw_char8(' ', row, column, invert);
  }
  if (value < 10000) {
    display_draw_char8(' ', row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 10000) % 10, row, column + 1U & 0xff, invert);
  }
  if (value < 1000) {
    display_draw_char8(' ', row, column + 2U & 0xff, invert);
  } else {
    display_draw_digit((value / 1000) % 10, row, column + 2U & 0xff, invert);
  }
  if (value < 100) {
    display_draw_char8(' ', row, column + 3U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 3U & 0xff, invert);
  }
  if (value < 10) {
    display_draw_char8(' ', row, column + 4U & 0xff, invert);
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
    display_draw_char8('-', row, column, invert);
    magnitude = 100U - angle & 0xff;
    if (magnitude < 10) {
      display_draw_char8(' ', row, column + 1U & 0xff, invert);
    } else {
      display_draw_digit((magnitude / 10) % 10, row, column + 1U & 0xff, invert);
    }
    display_draw_digit(magnitude % 10, row, column + 2U & 0xff, invert);
  } else {
    magnitude = angle - 100U & 0xff;
    if (magnitude == 0) {
      display_draw_char8(' ', row, column, invert);
    } else {
      display_draw_char8('+', row, column, invert);
    }
    if (magnitude < 10) {
      display_draw_char8(' ', row, column + 1U & 0xff, invert);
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
    display_draw_char8('+', row, column, invert);
    offset = 0x148 - offset;
    if (offset < 100) {
      display_draw_char8(' ', row, column + 1U & 0xff, invert);
    } else {
      display_draw_digit(offset / 100 & 0xff, row, column + 1U & 0xff, invert);
    }
    if (offset < 10) {
      display_draw_char8(' ', row, column + 2U & 0xff, invert);
    } else {
      display_draw_digit((offset / 10) % 10, row, column + 2U & 0xff, invert);
    }
    display_draw_digit(offset % 10, row, column + 3U & 0xff, invert);
  } else {
    offset = offset - 0x148;
    if (offset == 0) {
      display_draw_char8(' ', row, column, invert);
    } else {
      display_draw_char8('-', row, column, invert);
    }
    if (offset < 100) {
      display_draw_char8(' ', row, column + 1U & 0xff, invert);
    } else {
      display_draw_digit(offset / 100 & 0xff, row, column + 1U & 0xff, invert);
    }
    if (offset < 10) {
      display_draw_char8(' ', row, column + 2U & 0xff, invert);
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
    display_draw_char8(' ', row, column, invert);
  } else {
    display_draw_digit(value / 10 & 0xff, row, column, invert);
  }
  display_draw_digit(value % 10, row, column + 1U & 0xff, invert);
  return;
}

/* 固定 1 位小数（4 位整数 + '.' + 1 位小数），如 XX.X */
void display_draw_fixed_1dec(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 1000) {
    display_draw_char8(' ', row, column, invert);
  } else {
    display_draw_digit(value / 1000 & 0xff, row, column, invert);
  }
  if (value < 100) {
    display_draw_char8(' ', row, column + 1U & 0xff, invert);
  } else {
    display_draw_digit((value / 100) % 10, row, column + 1U & 0xff, invert);
  }
  display_draw_digit((value / 10) % 10, row, column + 2U & 0xff, invert);
  display_draw_char8('.', row, column + 3U & 0xff, invert);
  display_draw_digit(value % 10, row, column + 4U & 0xff, invert);
  return;
}

/* 1 位小数（2 位整数 + '.' + 1 位小数） */
void display_draw_decimal1(uint32_t value, uint32_t row, int column, uint32_t invert) {
  if (value < 100) {
    display_draw_char8(' ', row, column, invert);
  } else {
    display_draw_digit(value / 100 & 0xff, row, column, invert);
  }
  display_draw_digit((value / 10) % 10, row, column + 1U & 0xff, invert);
  display_draw_char8('.', row, column + 2U & 0xff, invert);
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
