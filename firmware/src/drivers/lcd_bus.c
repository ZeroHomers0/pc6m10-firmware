/* 12864 LCD 总线时序、背光与初始化。 */

#include <stdbool.h>
#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "system/system.h"
#include "bsp/gpio.h"
#include "bsp/board_pins.h"
#include "drivers/lcd.h"
#include "app/ui_strings.h"

/* LCD 背光控制线：on<1 关闭，否则开启。 */

void lcd_backlight_set(int on) {
  if (on < 1) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_BACKLIGHT_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_BACKLIGHT_MASK;
  }
  return;
}

/* 写一个字节到数据线 DB0-7（P1.0-7），按位 SET/CLR */
void lcd_write_data_byte(uint32_t byte_value) {
  if ((byte_value & 0x80) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB7_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB7_MASK;
  }
  if ((byte_value & 0x40) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB6_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB6_MASK;
  }
  if ((byte_value & 0x20) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB5_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB5_MASK;
  }
  if ((byte_value & 0x10) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB4_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB4_MASK;
  }
  if ((byte_value & 8) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB3_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB3_MASK;
  }
  if ((byte_value & 4) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB2_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB2_MASK;
  }
  if ((byte_value & 2) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB1_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB1_MASK;
  }
  if ((byte_value & 1) == 0) {
    FIO1->CLR = FIO1->CLR | LCD_FIO1_DATA_DB0_MASK;
  } else {
    FIO1->SET = FIO1->SET | LCD_FIO1_DATA_DB0_MASK;
  }
  return;
}

/* 写显示数据（RS=1，P1.27）：invert 非 0 时按位取反发送；
 * 时序为 Setup → 数据总线写入 → E 脉冲锁存。 */
void display_write_data(uint32_t byte_value, int invert) {
  FIO1->SET = FIO1->SET | LCD_FIO1_RS_MASK; /* P1.27 RS=1（数据模式） */
  delay_busy_loops(1);
  if (invert == 0) {
    lcd_write_data_byte(byte_value);
  } else {
    lcd_write_data_byte(byte_value ^ 0xff);
  }
  delay_busy_loops(1);
  FIO1->SET = FIO1->SET | LCD_FIO1_EN_MASK; /* P1.28 E=1 */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | LCD_FIO1_EN_MASK; /* P1.28 E=0 */
  delay_busy_loops(1);
  return;
}

/* 写显示命令（RS=0，P1.27）。 */
void display_write_command(uint32_t cmd) {
  FIO1->CLR = FIO1->CLR | LCD_FIO1_RS_MASK; /* P1.27 RS=0（命令模式） */
  delay_busy_loops(1);
  lcd_write_data_byte(cmd);
  delay_busy_loops(1);
  FIO1->SET = FIO1->SET | LCD_FIO1_EN_MASK; /* E=1 */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | LCD_FIO1_EN_MASK; /* E=0 */
  delay_busy_loops(1);
  return;
}

/* 清屏：上下两半各 8 页，每页 64 字节写 0 */
void display_clear(void) {
  uint8_t column;
  uint8_t page;

  FIO1->SET = FIO1->SET | LCD_FIO1_CS1_MASK; /* CS1=1（上半屏） */
  FIO1->CLR = FIO1->CLR | LCD_FIO1_CS2_MASK; /* CS2=0 */
  delay_busy_loops(10);
  display_write_command(0xc0); /* 起始行=0 */
  for (page = 0; page < 8; page = page + 1) {
    display_write_command(page + 0xb8); /* 页 0..7 */
    for (column = 0; column < 0x40; column = column + 1) {
      display_write_data(0, 0);
    }
  }
  FIO1->CLR = FIO1->CLR | LCD_FIO1_CS1_MASK;
  FIO1->SET = FIO1->SET | LCD_FIO1_CS2_MASK;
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
  FIO1->DIR = FIO1->DIR | LCD_FIO1_RS_MASK;        /* FIODIR bit27 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_EN_MASK;        /* bit28 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_CS1_MASK;       /* bit26 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_CS2_MASK;       /* bit25 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB0_MASK;  /* bit0 DB0 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB1_MASK;  /* bit1 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB2_MASK;  /* bit4 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB3_MASK;  /* bit8 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB4_MASK;  /* bit9 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB5_MASK;  /* bit10 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB6_MASK;  /* bit14 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_DATA_DB7_MASK;  /* bit15 */
  FIO1->DIR = FIO1->DIR | LCD_FIO1_BACKLIGHT_MASK; /* bit24 */
  FIO1->CLR = FIO1->CLR | LCD_FIO1_BACKLIGHT_MASK; /* RES=0 */
  FIO1->CLR = FIO1->CLR | LCD_FIO1_RS_MASK;        /* R/W=0 */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | LCD_FIO1_EN_MASK; /* E=0 */
  delay_busy_loops(1);
  FIO1->SET = FIO1->SET | LCD_FIO1_CS1_MASK;
  FIO1->CLR = FIO1->CLR | LCD_FIO1_CS2_MASK;
  delay_busy_loops(1);
  display_write_command(0xc0);
  display_write_command(0x3f); /* DISPLAY ON */
  delay_busy_loops(1);
  FIO1->CLR = FIO1->CLR | LCD_FIO1_CS1_MASK;
  FIO1->SET = FIO1->SET | LCD_FIO1_CS2_MASK;
  delay_busy_loops(1);
  display_write_command(0xc0);
  display_write_command(0x3f);
  delay_busy_loops(1);
  display_clear();
  return;
}
