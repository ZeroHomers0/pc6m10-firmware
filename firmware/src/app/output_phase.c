/* 输出相位与外部中断处理：频率锁定、触发预置和中断入口。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "bsp/gpio.h"
#include "drivers/timer.h"
#include "app/output_stage.h"
#include "app/closed_loop.h"

/* EINT1 ISR：清中断，置 input_state=2（正转），eint1_flag=1 */
void EINT1_IRQHandler(void) {
  SYSTEM_CONTROL->external_interrupt = SYSTEM_CONTROL->external_interrupt | 2; /* EXTINT 清 EINT1 */
  if (output_input_state == '\0') {
    output_input_state = 2;
  }
  output_eint1_flag = 1;
  return;
}

/* EINT2 ISR：清中断，置 input_state=1（反转），eint2_flag=1 */
void EINT2_IRQHandler(void) {
  SYSTEM_CONTROL->external_interrupt = SYSTEM_CONTROL->external_interrupt | 4; /* EXTINT 清 EINT2 */
  if (output_input_state == '\0') {
    output_input_state = 1;
  }
  output_eint2_flag = 1;
  return;
}

/* 相位中断处理：对过零输入消抖、锁定频率、处理保持超时复位并预置 TIMER2 触发参数。 */
static void output_process_phase_interrupt(void) {
  volatile uint8_t *work_ptr;
  volatile uint8_t *scale_byte_ptr;
  work_ptr = &output_debounce_counter;
  output_debounce_counter = output_debounce_counter + '\x01';
  if (9 < (uint8_t)*work_ptr) {
    *work_ptr = 0;
    if ((0x60 < (uint8_t)system_phase_counter) && ((uint8_t)system_phase_counter < 0x68)) {
      output_frequency = '2'; /* '2' = 50Hz 档 */
      *(volatile uint32_t *)&output_hold_counter = 0;
    }
    if ((0x51 < (uint8_t)system_phase_counter) && ((uint8_t)system_phase_counter < 0x56)) {
      output_frequency = '<'; /* '<' = 60Hz 档 */
      *(volatile uint32_t *)&output_hold_counter = 0;
    }
    work_ptr = &output_hold_counter_byte;
    if (((((uint8_t)system_phase_counter < 0x61) || (0x67 < (uint8_t)system_phase_counter)) &&
         (output_frequency == '2')) &&
        (*(volatile int *)&output_hold_counter = *(volatile int *)&output_hold_counter + 1,
         4 < *(volatile uint32_t *)work_ptr)) {
      /* —— 50Hz 相位保持超时 → 停机复位 —— */
      *(volatile uint32_t *)work_ptr = 0;
      output_frequency = 0;
      parameter_output_mode = 0;
      board_outputs_set_safe();
      *(volatile uint32_t *)&output_ramp_counter = 0;
      *(volatile uint32_t *)&output_ramp_value = 0;
      *(volatile uint32_t *)&output_ramp_target = 0;
      *(volatile uint32_t *)&output_setpoint = 0;
      bsp_gpio_p0_22_set(0);
      bsp_gpio_p1_22_set(0);
      *(volatile uint32_t *)&output_run_state = 0;
      output_limit_status = 0;
      *(volatile uint32_t *)&output_fault_flags =
          *(volatile uint32_t *)&output_fault_flags | FAULT_EMERGENCY_STOP;
    }
    work_ptr = &output_hold_counter_byte;
    if ((((uint8_t)system_phase_counter < 0x52) || (0x55 < (uint8_t)system_phase_counter)) &&
        ((output_frequency == '<' &&
          (*(volatile int *)&output_hold_counter = *(volatile int *)&output_hold_counter + 1,
           4 < *(volatile uint32_t *)work_ptr)))) {
      /* —— 60Hz 相位保持超时 → 停机复位 —— */
      *(volatile uint32_t *)work_ptr = 0;
      output_frequency = 0;
      parameter_output_mode = 0;
      board_outputs_set_safe();
      *(volatile uint32_t *)&output_ramp_counter = 0;
      *(volatile uint32_t *)&output_ramp_value = 0;
      *(volatile uint32_t *)&output_ramp_target = 0;
      *(volatile uint32_t *)&output_setpoint = 0;
      bsp_gpio_p0_22_set(0);
      bsp_gpio_p1_22_set(0);
      *(volatile uint32_t *)&output_run_state = 0;
      output_limit_status = 0;
      *(volatile uint32_t *)&output_fault_flags =
          *(volatile uint32_t *)&output_fault_flags | FAULT_EMERGENCY_STOP;
    }
    system_phase_counter = 0;
  }
  if (((*(volatile uint32_t *)&output_run_state < 2) ||
       (7 < *(volatile uint32_t *)&output_run_state)) ||
      ((*(volatile int *)&output_fault_flags != 0 || ((uint8_t)output_frequency < '2')))) {
    board_outputs_set_safe(); /* 非法态/停机 → 复位输出 */
  } else {
    /* —— 输出预置：根据 freq_hz + out_phase 计算触发参数 —— */
    TIMER2->TCR = 2;
    TIMER2->IR = 0xff;
    work_ptr = &output_scale_byte;
    if (parameter_output_phase == '\0') {
      if (output_frequency == '2') {
        /* 50Hz、单相出 */
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)&output_setpoint;
        scale_byte_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = (uint32_t)(*(volatile int *)work_ptr * 0x58) / 100;
        work_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)scale_byte_ptr / 100;
        if (0x2730 < *(volatile uint32_t *)work_ptr) {
          *(volatile uint32_t *)&output_scale = 0x2730;
        }
        *(volatile uint32_t *)&output_divisor =
            (uint32_t)((0x2731 - *(volatile int *)&output_scale) * 10) / 0x22d;
        if (output_mode == '\x01') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x1800 +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x38) -
                        *(volatile int *)&output_scale;
        }
        if (output_mode == '\x02') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x1814 +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x38) -
                        *(volatile int *)&output_scale;
        }
      }
      work_ptr = &output_scale_byte;
      if (output_frequency == '<') {
        /* 60Hz、单相出 */
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)&output_setpoint;
        scale_byte_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = (uint32_t)(*(volatile int *)work_ptr * 0x50) / 100;
        work_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)scale_byte_ptr / 100;
        if (0x23a0 < *(volatile uint32_t *)work_ptr) {
          *(volatile uint32_t *)&output_scale = 0x23a0;
        }
        *(volatile uint32_t *)&output_divisor =
            (uint32_t)((0x23a1 - *(volatile int *)&output_scale) * 10) / 0x1fb;
        if (output_mode == '\x01') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x11d7 +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x33) -
                        *(volatile int *)&output_scale;
        }
        if (output_mode == '\x02') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x11eb +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x33) -
                        *(volatile int *)&output_scale;
        }
      }
    }
    work_ptr = &output_scale_byte;
    if (parameter_output_phase == '\x01') {
      if (output_frequency == '2') {
        /* 50Hz、三相出 */
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)&output_setpoint;
        scale_byte_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = (uint32_t)(*(volatile int *)work_ptr << 7) / 100;
        work_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)scale_byte_ptr / 100;
        if (0x3903 < *(volatile uint32_t *)work_ptr) {
          *(volatile uint32_t *)&output_scale = 0x3903;
        }
        *(volatile uint32_t *)&output_divisor =
            (uint32_t)((0x3904 - *(volatile int *)&output_scale) * 10) / 0x32b;
        if (output_mode == '\x01') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x2ab5 +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x38) -
                        *(volatile int *)&output_scale;
        }
        if (output_mode == '\x02') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x2ac9 +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x38) -
                        *(volatile int *)&output_scale;
        }
      }
      work_ptr = &output_scale_byte;
      if (output_frequency == '<') {
        /* 60Hz、三相出 */
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)&output_setpoint;
        scale_byte_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = (uint32_t)(*(volatile int *)work_ptr * 0x70) / 100;
        work_ptr = &output_scale_byte;
        *(volatile uint32_t *)&output_scale = *(volatile uint32_t *)scale_byte_ptr / 100;
        if (0x31e0 < *(volatile uint32_t *)work_ptr) {
          *(volatile uint32_t *)&output_scale = 0x31e0;
        }
        *(volatile uint32_t *)&output_divisor =
            (uint32_t)((0x31e1 - *(volatile int *)&output_scale) * 10) / 0x2c5;
        if (output_mode == '\x01') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x20af +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x33) -
                        *(volatile int *)&output_scale;
        }
        if (output_mode == '\x02') {
          TIMER2->MR0 = (*(volatile int *)&frequency_adjust_value * 10 + 0x20b9 +
                         (uint32_t)(uint8_t)parameter_master_slave_offset * 0x33) -
                        *(volatile int *)&output_scale;
        }
      }
    }
    TIMER2->TCR = 1;
  }
}

/* 外部急停/控制锁存中断：记录输入状态与模式并执行相位中断处理。 */
void EINT3_IRQHandler(void) {
  SYSTEM_CONTROL->external_interrupt = SYSTEM_CONTROL->external_interrupt | 8; /* EXTINT 清 EINT3 */
  if (*(volatile int *)&output_run_state == 0) {
    if (output_input_state == '\x01') {
      output_mode = 1;
    }
    if (output_input_state == '\x02') {
      output_mode = 2;
    }
    output_input_state = 0;
  }
  output_eint3_flag = 1;
  output_process_phase_interrupt();
  return;
}

/* TIMER2 ISR：清中断、disp_scan 复位、TIMER1 周期重载
 * 局部：timer_base = TIMER 寄存器基址（先 output_timer2_registers 后 00010030） */
void TIMER2_IRQHandler(void) {
  TIMER2->IR = 0xff; /* TIMER2 IR 清中断 */
  TIMER2->TCR = 2;
  output_scan_counter = 0;
  TIMER1->TCR = 2;
  TIMER1->IR = 0xff;
  TIMER1->MR0 = OUTPUT_TRIGGER_WINDOW; /* 触发窗口 */
  TIMER1->TCR = 1;
  return;
}
