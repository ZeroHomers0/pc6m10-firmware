/* LCD 12864 动态扫描（TIMER1 中断）。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "drivers/lcd.h"
#include "drivers/timer.h"

/* LCD 扫描行分区边界（行计数 1..240）。 */
enum {
  LCD_SCAN_REGION_ROWS = 0x28,
  LCD_SCAN_ROW_REGION0_LAST = 0x28,
  LCD_SCAN_ROW_REGION1_LAST = 0x50,
  LCD_SCAN_ROW_REGION2_LAST = 0x78,
  LCD_SCAN_ROW_REGION3_LAST = 0xa0,
  LCD_SCAN_ROW_REGION4_LAST = 0xc8,
  LCD_SCAN_ROW_REGION5_LAST = 0xf0
};

/* 按扫描行计数更新 LCD 的 COM/SEG 控制线状态。 */
static void lcd_scan_update_rows(void) {
  if ((output_scan_counter != '\0') &&
      ((uint8_t)output_scan_counter <= LCD_SCAN_ROW_REGION0_LAST)) {
    /* —— 区域 0（行 1..0x28）—— */
    if (output_mode == '\x01') {
      if ((uint32_t)(uint8_t)output_scan_counter ==
          ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
        FIO2->SET = FIO2->SET | 0x200;
        FIO0->SET = FIO0->SET | 0x80000;
        FIO2->SET = FIO2->SET | 0x20;
        FIO2->SET = FIO2->SET | 0x40;
      } else {
        FIO2->CLR = FIO2->CLR | 0x200;
        FIO0->CLR = FIO0->CLR | 0x80000;
        FIO2->CLR = FIO2->CLR | 0x20;
        FIO2->CLR = FIO2->CLR | 0x40;
      }
    } else if ((uint32_t)(uint8_t)output_scan_counter ==
               ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
      FIO0->SET = FIO0->SET | 0x20000;
      FIO0->SET = FIO0->SET | 0x10000;
      FIO2->SET = FIO2->SET | 0x80;
      FIO0->SET = FIO0->SET | 0x100;
    } else {
      FIO0->CLR = FIO0->CLR | 0x20000;
      FIO0->CLR = FIO0->CLR | 0x10000;
      FIO2->CLR = FIO2->CLR | 0x80;
      FIO0->CLR = FIO0->CLR | 0x100;
    }
  }
  if ((LCD_SCAN_ROW_REGION0_LAST < (uint8_t)output_scan_counter) &&
      ((uint8_t)output_scan_counter <= LCD_SCAN_ROW_REGION1_LAST)) {
    /* —— 区域 1（行 0x29..0x50）—— */
    if (output_mode == '\x01') {
      if ((uint32_t)(uint8_t)output_scan_counter ==
          ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
        FIO0->SET = FIO0->SET | 0x10000;
        FIO0->SET = FIO0->SET | 0x80000;
        FIO0->SET = FIO0->SET | 0x100;
        FIO2->SET = FIO2->SET | 0x40;
      } else {
        FIO0->CLR = FIO0->CLR | 0x10000;
        FIO0->CLR = FIO0->CLR | 0x80000;
        FIO0->CLR = FIO0->CLR | 0x100;
        FIO2->CLR = FIO2->CLR | 0x40;
      }
    } else if ((uint32_t)(uint8_t)output_scan_counter ==
               ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
      FIO0->SET = FIO0->SET | 0x80000;
      FIO0->SET = FIO0->SET | 0x10000;
      FIO2->SET = FIO2->SET | 0x40;
      FIO0->SET = FIO0->SET | 0x100;
    } else {
      FIO0->CLR = FIO0->CLR | 0x80000;
      FIO0->CLR = FIO0->CLR | 0x10000;
      FIO2->CLR = FIO2->CLR | 0x40;
      FIO0->CLR = FIO0->CLR | 0x100;
    }
  }
  if ((LCD_SCAN_ROW_REGION1_LAST < (uint8_t)output_scan_counter) &&
      ((uint8_t)output_scan_counter <= LCD_SCAN_ROW_REGION2_LAST)) {
    /* —— 区域 2（行 0x51..0x78）—— */
    if (output_mode == '\x01') {
      if ((uint32_t)(uint8_t)output_scan_counter ==
          ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
        FIO0->SET = FIO0->SET | 0x10000;
        FIO0->SET = FIO0->SET | 0x20000;
        FIO0->SET = FIO0->SET | 0x100;
        FIO2->SET = FIO2->SET | 0x80;
      } else {
        FIO0->CLR = FIO0->CLR | 0x10000;
        FIO0->CLR = FIO0->CLR | 0x20000;
        FIO0->CLR = FIO0->CLR | 0x100;
        FIO2->CLR = FIO2->CLR | 0x80;
      }
    } else if ((uint32_t)(uint8_t)output_scan_counter ==
               ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
      FIO0->SET = FIO0->SET | 0x80000;
      FIO2->SET = FIO2->SET | 0x200;
      FIO2->SET = FIO2->SET | 0x40;
      FIO2->SET = FIO2->SET | 0x20;
    } else {
      FIO0->CLR = FIO0->CLR | 0x80000;
      FIO2->CLR = FIO2->CLR | 0x200;
      FIO2->CLR = FIO2->CLR | 0x40;
      FIO2->CLR = FIO2->CLR | 0x20;
    }
  }
  if ((LCD_SCAN_ROW_REGION2_LAST < (uint8_t)output_scan_counter) &&
      ((uint8_t)output_scan_counter <= LCD_SCAN_ROW_REGION3_LAST)) {
    /* —— 区域 3（行 0x79..0xA0）—— */
    if (output_mode == '\x01') {
      if ((uint32_t)(uint8_t)output_scan_counter ==
          ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
        FIO0->SET = FIO0->SET | 0x8000;
        FIO0->SET = FIO0->SET | 0x20000;
        FIO0->SET = FIO0->SET | 0x80;
        FIO2->SET = FIO2->SET | 0x80;
      } else {
        FIO0->CLR = FIO0->CLR | 0x8000;
        FIO0->CLR = FIO0->CLR | 0x20000;
        FIO0->CLR = FIO0->CLR | 0x80;
        FIO2->CLR = FIO2->CLR | 0x80;
      }
    } else if ((uint32_t)(uint8_t)output_scan_counter ==
               ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
      FIO0->SET = FIO0->SET | 0x40000;
      FIO2->SET = FIO2->SET | 0x200;
      FIO2->SET = FIO2->SET | 0x100;
      FIO2->SET = FIO2->SET | 0x20;
    } else {
      FIO0->CLR = FIO0->CLR | 0x40000;
      FIO2->CLR = FIO2->CLR | 0x200;
      FIO2->CLR = FIO2->CLR | 0x100;
      FIO2->CLR = FIO2->CLR | 0x20;
    }
  }
  if ((LCD_SCAN_ROW_REGION3_LAST < (uint8_t)output_scan_counter) &&
      ((uint8_t)output_scan_counter <= LCD_SCAN_ROW_REGION4_LAST)) {
    /* —— 区域 4（行 0xA1..0xC8）—— */
    if (output_mode == '\x01') {
      if ((uint32_t)(uint8_t)output_scan_counter ==
          ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
        FIO0->SET = FIO0->SET | 0x8000;
        FIO0->SET = FIO0->SET | 0x40000;
        FIO0->SET = FIO0->SET | 0x80;
        FIO2->SET = FIO2->SET | 0x100;
      } else {
        FIO0->CLR = FIO0->CLR | 0x8000;
        FIO0->CLR = FIO0->CLR | 0x40000;
        FIO0->CLR = FIO0->CLR | 0x80;
        FIO2->CLR = FIO2->CLR | 0x100;
      }
    } else if ((uint32_t)(uint8_t)output_scan_counter ==
               ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
      FIO0->SET = FIO0->SET | 0x40000;
      FIO0->SET = FIO0->SET | 0x8000;
      FIO2->SET = FIO2->SET | 0x100;
      FIO0->SET = FIO0->SET | 0x80;
    } else {
      FIO0->CLR = FIO0->CLR | 0x40000;
      FIO0->CLR = FIO0->CLR | 0x8000;
      FIO2->CLR = FIO2->CLR | 0x100;
      FIO0->CLR = FIO0->CLR | 0x80;
    }
  }
  if ((LCD_SCAN_ROW_REGION4_LAST < (uint8_t)output_scan_counter) &&
      ((uint8_t)output_scan_counter <= LCD_SCAN_ROW_REGION5_LAST)) {
    /* —— 区域 5（行 0xC9..0xF0）—— */
    if (output_mode == '\x01') {
      if ((uint32_t)(uint8_t)output_scan_counter ==
          ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
        FIO2->SET = FIO2->SET | 0x200;
        FIO0->SET = FIO0->SET | 0x40000;
        FIO2->SET = FIO2->SET | 0x20;
        FIO2->SET = FIO2->SET | 0x100;
      } else {
        FIO2->CLR = FIO2->CLR | 0x200;
        FIO0->CLR = FIO0->CLR | 0x40000;
        FIO2->CLR = FIO2->CLR | 0x20;
        FIO2->CLR = FIO2->CLR | 0x100;
      }
    } else if ((uint32_t)(uint8_t)output_scan_counter ==
               ((int)(uint32_t)(uint8_t)output_scan_counter >> 1) * 2) {
      FIO0->SET = FIO0->SET | 0x20000;
      FIO0->SET = FIO0->SET | 0x8000;
      FIO2->SET = FIO2->SET | 0x80;
      FIO0->SET = FIO0->SET | 0x80;
    } else {
      FIO0->CLR = FIO0->CLR | 0x20000;
      FIO0->CLR = FIO0->CLR | 0x8000;
      FIO2->CLR = FIO2->CLR | 0x80;
      FIO0->CLR = FIO0->CLR | 0x80;
    }
  }
  if (LCD_SCAN_ROW_REGION5_LAST < (uint8_t)output_scan_counter) {
    output_scan_counter = 0;
  }
}

/* TIMER1 中断：推进 LCD 扫描行计数并根据行位置重装 TIMER1 周期。 */
void TIMER1_IRQHandler(void) {
  volatile uint8_t *scan_counter_ptr;

  TIMER1->IR = 0xff;
  TIMER1->TCR = 2;
  scan_counter_ptr = &output_scan_counter;
  output_scan_counter = output_scan_counter + '\x01';
  if ((uint32_t)(uint8_t)*scan_counter_ptr ==
      ((uint8_t)*scan_counter_ptr / LCD_SCAN_REGION_ROWS) * LCD_SCAN_REGION_ROWS) {
    if (output_frequency == '2') {
      TIMER1->MR0 = TIMER1_MR0_50HZ;
    }
    if (output_frequency == '<') {
      TIMER1->MR0 = TIMER1_MR0_60HZ;
    }
  } else {
    TIMER1->MR0 = OUTPUT_TRIGGER_WINDOW;
  }
  if ((uint8_t)output_scan_counter <= LCD_SCAN_ROW_REGION5_LAST) {
    TIMER1->TCR = 1;
  }

  lcd_scan_update_rows();
  return;
}
