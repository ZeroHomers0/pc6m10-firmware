/* LCD 12864 动态扫描（TIMER1 中断）。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "drivers/lcd.h"
#include "drivers/timer.h"

/* TIMER1 ISR：LCD 12864 动态扫描
 * disp_scan(状态槽/状态槽/状态槽) 行计数（0..0xF0，每 0x28 行一组，
 * 共 4 个区域/页），按 mode_byte 与奇偶行控制 FIO1/FIO2 各 COM/SEG 位；
 * output_timer1_registers=TIMER1 基址，MR0 按 freq_hz('2'=0x488/'<'=0x261) 或 0x36 逐行
 * 局部：gpio_base1/gpio_base2 = FIO 池各区域基址（output_fio_base/00010454/00010640，字节偏移） */

static void lcd_scan_update_rows(void) {
  if ((output_scan_counter != '\0') && ((uint8_t)output_scan_counter < 0x29)) {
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
  if ((0x28 < (uint8_t)output_scan_counter) && ((uint8_t)output_scan_counter < 0x51)) {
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
  if ((0x50 < (uint8_t)output_scan_counter) && ((uint8_t)output_scan_counter < 0x79)) {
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
  if ((0x78 < (uint8_t)output_scan_counter) && ((uint8_t)output_scan_counter < 0xa1)) {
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
  if ((0xa0 < (uint8_t)output_scan_counter) && ((uint8_t)output_scan_counter < 0xc9)) {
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
  if ((200 < (uint8_t)output_scan_counter) && ((uint8_t)output_scan_counter < 0xf1)) {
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
  if (0xf0 < (uint8_t)output_scan_counter) {
    output_scan_counter = 0;
  }
}

void TIMER1_IRQHandler(void) {
  volatile uint8_t *scan_counter_ptr;

  TIMER1->IR = 0xff;
  TIMER1->TCR = 2;
  scan_counter_ptr = &output_scan_counter;
  output_scan_counter = output_scan_counter + '\x01';
  if ((uint32_t)(uint8_t)*scan_counter_ptr == ((uint8_t)*scan_counter_ptr / 0x28) * 0x28) {
    if (output_frequency == '2') {
      TIMER1->MR0 = 0x488;
    }
    if (output_frequency == '<') {
      TIMER1->MR0 = 0x261;
    }
  } else {
    TIMER1->MR0 = 0x36;
  }
  if ((uint8_t)output_scan_counter < 0xf1) {
    TIMER1->TCR = 1;
  }

  lcd_scan_update_rows();
  return;
}
