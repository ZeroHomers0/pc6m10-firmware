/* 面板输入与端子输入扫描、消抖和联锁检查。 */

#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "bsp/board_pins.h"
#include "bsp/lpc1765_regs.h"
#include "app/input.h"

uint8_t input_scan(void) {
  volatile uint32_t *scan_counter_ptr;
  volatile uint8_t *counter_ptr;

  scan_counter_ptr = &input_scan_counter;
  /* —— 任一编码器相位未就绪（输入为 0）→ 进入扫描 —— */
  if ((((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) == 0) ||
         ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) == 0)) ||
        ((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) == 0)) ||
       (((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) == 0 ||
         ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) == 0)))) ||
      ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) == 0)) {
    input_scan_counter = input_scan_counter + 1;
    if (*scan_counter_ptr == 0x19) {
      /* 连续 0x19 拍后锁存旋转方向（A/B 相组合，1..6） */
      if ((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) == 0) &&
           ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
          (((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0 &&
            ((((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)) &&
              ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))))) {
        input_direction_latch = 1;
      }
      if (((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
            ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) == 0)) &&
           (((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0 &&
             (((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)))))) &&
          ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)) {
        input_direction_latch = 2;
      }
      if (((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
            ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
           ((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) == 0)) &&
          ((((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
             ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)) &&
            ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))) {
        input_direction_latch = 3;
      }
      if ((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
           ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
          (((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0 &&
            ((((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) == 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)) &&
              ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))))) {
        input_direction_latch = 4;
      }
      if ((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
           ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
          ((((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0 &&
             (((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) == 0)))) &&
            ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))) {
        input_direction_latch = 5;
      }
      if ((((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
             ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
            ((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0)) &&
           (((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
             ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)))) &&
          ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) == 0)) {
        input_direction_latch = 6;
      }
    }
    if (0xf9 < input_scan_counter) {
      input_scan_counter = 0xf5;
      input_direction_latch = 0;
      counter_ptr = &input_encoder_counter;
      if ((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) == 0) &&
           ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
          (((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0 &&
            ((((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)) &&
              ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))))) {
        input_encoder_counter = input_encoder_counter + 1;
        if (0xb < *counter_ptr) {
          *counter_ptr = 0xb;
        }
        if (input_encoder_counter == 10) {
          return KEY_SLOW_UP; /* 0x0B = 慢加事件（计数 10） */
        }
      }
      counter_ptr = &input_encoder_counter;
      if ((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
           ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) == 0)) &&
          ((((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0 &&
             (((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)))) &&
            ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))) {
        return KEY_FAST_UP; /* 0x16 = 快加（A=1,B=0） */
      }
      if (((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
            ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
           ((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) == 0)) &&
          ((((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
             ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)) &&
            ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))) {
        return KEY_FAST_DOWN; /* 0x21 = 快减（P0.28=1,P0.27=1,P1.16=0） */
      }
      if ((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) != 0) &&
           ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) == 0)) &&
          (((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) == 0 &&
            ((((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) != 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)) &&
              ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))))) {
        input_encoder_counter = input_encoder_counter + 1;
        if (0x1f < *counter_ptr) {
          *counter_ptr = 0x1f;
        }
        if (input_encoder_counter == 0x1e) {
          return KEY_SLOW_DOWN; /* 0x17 = 慢减事件（计数 0x1E=30） */
        }
      }
      counter_ptr = &input_encoder_counter;
      if ((((FIO1->PIN & INPUT_ENCODER_A_FIO1_MASK) == 0) &&
           ((FIO1->PIN & INPUT_ENCODER_B_FIO1_MASK) != 0)) &&
          ((((FIO0->PIN & INPUT_ENCODER_A_FIO0_MASK) != 0 &&
             (((FIO0->PIN & INPUT_ENCODER_B_FIO0_MASK) == 0 &&
               ((FIO3->PIN & INPUT_ENCODER_A_FIO3_MASK) != 0)))) &&
            ((FIO3->PIN & INPUT_ENCODER_B_FIO3_MASK) != 0)))) {
        input_encoder_counter = input_encoder_counter + 1;
        if (0x1f < *counter_ptr) {
          *counter_ptr = 0x1f;
        }
        if (input_encoder_counter == 0x1e) {
          return KEY_COMBINED_SLOW_DOWN; /* 0x0E = 组合键事件（计数 0x1E） */
        }
      }
    }
  } else {
    /* —— 全部输入就绪（稳定）—— */
    if (0x18 < input_scan_counter) {
      input_scan_counter = 0;
      return input_direction_latch; /* 返回锁存方向 */
    }
    input_direction_latch = 0;
    input_scan_counter = 0;
    input_encoder_counter = 0;
  }
  return 0;
}
/* RUN/STOP 按钮扫描（P0.28/P0.27）
 * P0.28 低且 P0.27 高（RUN 按下，计数 0x32=50）→ 返回 7
 * P0.28 高且 P0.27 低（STOP 按下，计数 0x32）→ 返回 8
 * 双模式：状态槽==0 单次触发；!=0 保持模式（状态槽 锁存 7/8）
 * 状态槽 = FIO 池基址（0x2009C000） */
uint8_t input_scan_run_stop(void) {
  volatile uint8_t *counter_ptr;
  uint8_t event_code;

  counter_ptr = &input_run_counter;
  if (input_run_stop_mode == '\0') {
    /* —— 单次触发模式 —— */
    if (((FIO0->PIN & INPUT_RUN_FIO0_MASK) == 0) && ((FIO0->PIN & INPUT_STOP_FIO0_MASK) != 0)) {
      input_run_counter = input_run_counter + 1;
      if (*counter_ptr == 0x32) {
        *counter_ptr = 0x32;
        return TERMINAL_EVENT_START;
      }
      if (0x32 < input_run_counter) {
        input_run_counter = 0x32;
      }
    } else {
      input_run_counter = 0;
    }
    counter_ptr = &input_stop_counter;
    if (((FIO0->PIN & INPUT_RUN_FIO0_MASK) == 0) || ((FIO0->PIN & INPUT_STOP_FIO0_MASK) != 0)) {
      input_stop_counter = 0;
    } else {
      input_stop_counter = input_stop_counter + 1;
      if (*counter_ptr == 0x32) {
        *counter_ptr = 0x32;
        return TERMINAL_EVENT_STOP;
      }
      if (0x32 < input_stop_counter) {
        input_stop_counter = 0x32;
      }
    }
    event_code = 0;
  } else {
    /* —— 保持模式：去抖后锁存到 状态槽 —— */
    if ((FIO0->PIN & INPUT_RUN_FIO0_MASK) == 0) {
      input_run_counter = input_run_counter + 1;
      if (0x31 < *counter_ptr) {
        *counter_ptr = 0x32;
        input_run_stop_latch = TERMINAL_EVENT_START;
      }
    } else {
      input_run_counter = 0;
    }
    counter_ptr = &input_stop_counter;
    if ((FIO0->PIN & INPUT_RUN_FIO0_MASK) == 0) {
      input_stop_counter = 0;
    } else {
      input_stop_counter = input_stop_counter + 1;
      if (0x31 < *counter_ptr) {
        *counter_ptr = 0x32;
        input_run_stop_latch = TERMINAL_EVENT_STOP;
      }
    }
    event_code = input_run_stop_latch;
  }
  return event_code;
}

/* P0.9 去抖（24V 交流方波检测，阈值 0xF=15）：
 * 持续高 0xF 拍 → 返回 1（清零计数）；低 → 清零 */
uint32_t input_debounce_p09(void) {
  volatile uint8_t *counter_ptr;

  counter_ptr = &input_p09_counter;
  if ((FIO0->PIN & INPUT_P09_FIO0_MASK) == 0) { /* P0.9 低 */
    input_p09_counter = 0;
  } else {
    input_p09_counter = input_p09_counter + 1;
    if (0xf < *counter_ptr) {
      *counter_ptr = 0;
      return 1;
    }
  }
  return 0;
}

/* P1.16 去抖（外故障，阈值 0xFA=250）：
 * 高持续 0xFA 拍 → 返回 1；低持续 0xFA 拍 → 返回 2（边沿双向） */
uint32_t input_debounce_p116(void) {
  volatile uint8_t *counter_ptr;

  counter_ptr = &input_p116_high_counter;
  if ((FIO1->PIN & INPUT_P116_FIO1_MASK) == 0) { /* P1.16 低 */
    input_p116_high_counter = 0;
  } else {
    input_p116_high_counter = input_p116_high_counter + 1;
    if (0xfa < *counter_ptr) {
      *counter_ptr = 0xfa;
      return 1; /* 高沿 */
    }
  }
  counter_ptr = &input_p116_low_counter;
  if ((FIO1->PIN & INPUT_P116_FIO1_MASK) == 0) {
    input_p116_low_counter = input_p116_low_counter + 1;
    if (0xfa < *counter_ptr) {
      *counter_ptr = 0xfa;
      return 2; /* 低沿 */
    }
  } else {
    input_p116_low_counter = 0;
  }
  return 0;
}

/* P1.17 去抖（复位，阈值 0x32=50，同 P1.16 结构） */
uint32_t input_debounce_p117(void) {
  volatile uint8_t *counter_ptr;

  counter_ptr = &input_p117_high_counter;
  if ((FIO1->PIN & INPUT_P117_FIO1_MASK) == 0) { /* P1.17 低 */
    input_p117_high_counter = 0;
  } else {
    input_p117_high_counter = input_p117_high_counter + 1;
    if (0x32 < *counter_ptr) {
      *counter_ptr = 0x32;
      return 1;
    }
  }
  counter_ptr = &input_p117_low_counter;
  if ((FIO1->PIN & INPUT_P117_FIO1_MASK) == 0) {
    input_p117_low_counter = input_p117_low_counter + 1;
    if (0x32 < *counter_ptr) {
      *counter_ptr = 0x32;
      return 2;
    }
  } else {
    input_p117_low_counter = 0;
  }
  return 0;
}

/* P0.6 去抖（急停，阈值 0x32=50） */
uint32_t input_debounce_p06(void) {
  volatile uint8_t *counter_ptr;

  counter_ptr = &input_p06_high_counter;
  if ((FIO0->PIN & INPUT_P06_FIO0_MASK) == 0) { /* P0.6 低 */
    input_p06_high_counter = 0;
  } else {
    input_p06_high_counter = input_p06_high_counter + 1;
    if (0x32 < *counter_ptr) {
      *counter_ptr = 0x32;
      return 1;
    }
  }
  counter_ptr = &input_p06_low_counter;
  if ((FIO0->PIN & INPUT_P06_FIO0_MASK) == 0) {
    input_p06_low_counter = input_p06_low_counter + 1;
    if (0x32 < *counter_ptr) {
      *counter_ptr = 0x32;
      return 2;
    }
  } else {
    input_p06_low_counter = 0;
  }
  return 0;
}

/* P0.2 与 P0.3 双低联锁检查：同时为 0 → 返回 1（安全联锁），否则 0
 * main 中开机判断：<1 才进主循环，否则显示联锁错误屏 */
uint32_t input_check_interlock(void) {
  uint32_t result;

  if (((FIO0->PIN & 4) == 0) && ((FIO0->PIN & 8) == 0)) {
    result = 1;
  } else {
    result = 0;
  }
  return result;
}
