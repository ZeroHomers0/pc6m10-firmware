/* 输出级主流程：SCR 触发角、软起停、停机斜坡与运行控制。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "bsp/gpio.h"
#include "drivers/timer.h"
#include "app/output_stage.h"
#include "app/closed_loop.h"

/* 输出级内部控制常量。 */
enum {
  OUTPUT_RAMP_DIVISOR_SPAN = 15,       /* 量程到斜坡除数的换算跨度 */
  OUTPUT_LOCK_COUNTER_LIMIT = 1500,    /* 欠压/锁定判定计数阈值 */
  OUTPUT_RAMP_TARGET_SCALE_X100 = 760, /* 电流差到斜坡目标的比例（×100） */
  OUTPUT_RAMP_TARGET_OFFSET = 3805,    /* 斜坡目标基础偏移量 */
  OUTPUT_CURRENT_LIMIT_MAX = 6000,     /* 输出限流上限 */
  OUTPUT_FEEDBACK_LOSS_TICKS = 100,    /* 反馈丢失判定计数阈值 */
  OUTPUT_RAMP_PRESET_INDEX = 250       /* 启停预设斜坡表索引 */
};

#include "app/output_internal.h"

/* 输出级周期处理：每 9
 * 拍执行一次，完成保护检查、软起停斜坡、PID/开环给定、触发角计算、输出使能和停机复位。 */
void output_stage(void) {
  volatile uint8_t *scheduler_tick_ptr;
  volatile uint32_t *working_word_ptr;
  volatile uint32_t *working_value_ptr;
  volatile uint32_t *constant_voltage_output_ptr;
  volatile uint32_t *ramp_counter_ptr;
  uint32_t closed_loop_output;

  scheduler_tick_ptr = &output_tick_counter;
  if ((output_enable_state != 1) &&
      (output_tick_counter = output_tick_counter + 1, 9 < *scheduler_tick_ptr)) {
    *scheduler_tick_ptr = 0;
    working_word_ptr = &output_trigger_angle;
    output_trigger_angle =
        OUTPUT_ANGLE_FULL_DEG - parameter_start_phase; /* 触发角 = 180° - 当前角 */
    if (*working_word_ptr == 0) {
      *working_word_ptr = 1;
    }
    output_trigger_period = OUTPUT_ANGLE_FULL_DEG - parameter_phase_limit;
    if (parameter_output_mode == '\0') {
      output_soft_start_state = 0;
      if (parameter_control_mode == '\0') {
        output_ramp_divisor = parameter_current_range / OUTPUT_RAMP_DIVISOR_SPAN; /* 周期/15 换算 */
      }
      if (parameter_control_mode == '\x01') {
        output_ramp_divisor = parameter_voltage_range / OUTPUT_RAMP_DIVISOR_SPAN;
      }
      if (parameter_control_mode == '\x02') {
        output_current_scale = (parameter_current_limit * 1000) / parameter_current_range;
        output_ramp_divisor = parameter_current_range / OUTPUT_RAMP_DIVISOR_SPAN;
      }
    }
    if ((parameter_output_mode == '\x01') && (9 < adc_output_reference)) {

      output_check_overvoltage();

      output_check_undervoltage();

      output_check_phase_imbalance();
      working_value_ptr = &output_protection_counter;
      output_protection_counter = output_protection_counter + 1;
      if (OUTPUT_LOCK_COUNTER_LIMIT < *working_value_ptr) { /* 1500 拍 → 欠压/锁定标志 */
        output_protection_counter = 0;
        output_soft_start_state = 1;
      }
      if (parameter_control_mode == '\0') {

        output_current_difference = output_reference_average;
        pid_divisor_source = 0;
        if (output_run_state == 0) {
          output_run_state = 4;
          working_word_ptr = &output_setpoint;
          output_setpoint = 0;
          pid_accumulator = *working_word_ptr;
          pid_error_current = 0;
          pid_error_previous_term = 0;
          output_feedback_delta = 0;
          output_phase_mode = 0;
          output_current_limited = OUTPUT_SOFT_START_INITIAL; /* 软起累加初始 6001 */
        }
        if (output_run_state == 4) {
          output_current_difference = adc_output_reference;
          working_word_ptr = &output_ramp_counter;
          output_ramp_counter = /* 触发步进 = (OUTPUT_TRIGGER_PERIOD-角*6333/100)/50/除数 */
              (int)(((uint64_t)(OUTPUT_TRIGGER_PERIOD -
                                (uint32_t)(output_trigger_angle * OUTPUT_ANGLE_SCALE_X100) / 100) /
                     OUTPUT_FREQUENCY_DIVISOR) /
                    (uint64_t)parameter_soft_start_time);
          output_ramp_value = output_ramp_value + *working_word_ptr;
          if (output_limit_status == '\0') {
            output_ramp_target = (uint32_t)(output_trigger_angle * OUTPUT_ANGLE_SCALE_X100) / 100 +
                                 output_ramp_value;
            output_fault_state = 1;
          }
          if (output_limit_status == '\x01') {
            output_ramp_target = output_ramp_value;
            output_fault_state = 0;
          }
          working_word_ptr = &output_setpoint;
          output_setpoint = output_ramp_target * 100;
          pid_cached_output = *working_word_ptr;
          pid_accumulator = output_setpoint;
          pid_error_current = 0;
          pid_error_previous_term = 0;
          if ((output_current_difference * OUTPUT_RAMP_TARGET_SCALE_X100) / 100 +
                  OUTPUT_RAMP_TARGET_OFFSET <
              output_ramp_target) { /* 达目标 → 5 稳定 */
            output_run_state = 5;
          }
          if ((parameter_current_limit <= adc_field_output) &&
              (parameter_current_limit <= parameter_current_range)) {
            output_run_state = 5;
          }
          if (adc_gain_b_output < adc_voltage_output_scaled) {
            output_run_state = 5;
          }
        }
        if (output_run_state == 5) {

          output_fault_state = 0;
          working_value_ptr = &output_state_aux_b;
          if ((adc_field_output < parameter_current_limit) ||
              (output_reference_average <= adc_voltage_output)) {
            output_state_aux_b = output_state_aux_b + 1;
            if (OUTPUT_STABILITY_THRESHOLD < *working_value_ptr) {
              *working_value_ptr = 0;
              output_state_aux_a = 2;
              adc_voltage_output_scaled = adc_voltage_output_scaled;
              output_phase_mode = '\0';
            }
          } else {
            output_state_aux_a = 1;
            output_state_aux_b = 0;
          }
          working_value_ptr = &output_state_aux_c;
          if (output_reference_average < output_current_limited) {
            output_state_aux_c = output_state_aux_c + 1;
            if (10 < *working_value_ptr) {
              *working_value_ptr = 0;
              output_state_aux_a = 0;
              adc_voltage_output_scaled = adc_voltage_output_scaled;
              output_phase_mode = '\0';
            }
          } else {
            output_state_aux_c = 0;
          }
          if (((output_current_limited <= output_reference_average) &&
               (parameter_current_limit <= parameter_current_range)) &&
              (output_state_aux_a == 2)) {
            output_reference_average = output_current_limited;
            working_value_ptr = &output_current_limited;
            output_current_limited = output_current_limited + 1;
            if (OUTPUT_CURRENT_LIMIT_MAX < *working_value_ptr) {
              output_current_limited = OUTPUT_CURRENT_LIMIT_MAX;
            }
            adc_voltage_output_scaled = adc_voltage_output_scaled;
            output_phase_mode = '\0';
          }
          if (((parameter_current_limit <= parameter_current_range) && (output_state_aux_a == 1)) &&
              (parameter_voltage_range < parameter_current_range)) {
            pid_divisor_source = 1;
            if (output_phase_mode != '\x01') {
              output_phase_mode = '\x01';
              output_current_limited = adc_voltage_output_scaled;
            }
            if (output_current_limited < 2) {
              output_current_limited = 1;
            }
            output_reference_average = parameter_current_limit;
            adc_voltage_output_scaled = adc_field_output_scaled;
          }
          if (((adc_voltage_output_scaled <= output_reference_average) &&
               (parameter_current_limit <= parameter_current_range)) &&
              ((output_state_aux_a == 1 && (parameter_current_range <= parameter_voltage_range)))) {
            pid_divisor_source = 1;
            if (output_phase_mode != '\x01') {
              output_phase_mode = '\x01';
              output_current_limited = adc_voltage_output_scaled;
            }
            if (output_current_limited < 2) {
              output_current_limited = 1;
            }
            output_reference_average = parameter_current_limit;
            adc_voltage_output_scaled = adc_field_output_scaled;
          }
          if (((adc_voltage_output < 2) && (parameter_current_limit <= parameter_current_range)) &&
              (output_state_aux_a == 1)) {
            pid_divisor_source = 1;
            if (output_phase_mode != '\x01') {
              output_phase_mode = '\x01';
              output_current_limited = adc_voltage_output_scaled;
            }
            if (output_current_limited < 2) {
              output_current_limited = 1;
            }
            output_reference_average = parameter_current_limit;
            adc_voltage_output_scaled = adc_field_output_scaled;
          }
          working_value_ptr = &output_feedback_delta;
          if (((adc_voltage_output_raw < 5) && (output_soft_start_state == '\x01')) &&
              (parameter_feedback_mode == '\x01')) {
            output_feedback_delta = output_feedback_delta + 1;
            if (OUTPUT_FEEDBACK_LOSS_TICKS < *working_value_ptr) {
              output_fault_flags = output_fault_flags | FAULT_FEEDBACK_LOSS;
            }
          } else {
            output_feedback_delta = 0;
          }
          closed_loop_output =
              closed_loop_compute_throttled(output_reference_average, adc_voltage_output_scaled,
                                            parameter_active_gain_a, parameter_active_gain_b);
          output_setpoint = closed_loop_output;
        }
        if (((uint32_t)(output_upper_limit * OUTPUT_ANGLE_SCALE_X100) < output_setpoint ||
             output_upper_limit * OUTPUT_ANGLE_SCALE_X100 - output_setpoint == 0) &&
            (output_protection_mode == '\0')) {
          output_setpoint = output_upper_limit * OUTPUT_ANGLE_SCALE_X100; /* 输出上限钳位 */
        }
        if ((output_setpoint <= (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100)) &&
            (output_protection_mode == '\0')) {
          output_setpoint = output_lower_limit * OUTPUT_ANGLE_SCALE_X100; /* 输出下限钳位 */
        }
      }
      if (parameter_control_mode == '\x01') {

        output_current_difference = output_reference_average;
        pid_divisor_source = 0;
        if (output_run_state == 0) {
          output_run_state = 4;
          working_value_ptr = &output_setpoint;
          output_setpoint = 0;
          pid_accumulator = *working_value_ptr;
          pid_error_current = 0;
          pid_error_previous_term = 0;
          output_feedback_delta = 0;
          output_phase_mode = '\0';
          output_current_limited = OUTPUT_SOFT_START_INITIAL;
        }
        if (output_run_state == 4) {
          output_current_difference = adc_output_reference;
          working_word_ptr = &output_ramp_counter;
          output_ramp_counter =
              (int)(((uint64_t)(OUTPUT_TRIGGER_PERIOD -
                                (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100) / 100) /
                     OUTPUT_FREQUENCY_DIVISOR) /
                    (uint64_t)parameter_soft_start_time);
          output_ramp_value = output_ramp_value + *working_word_ptr;
          if (output_limit_status == '\0') {
            output_ramp_target =
                (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100) / 100 + output_ramp_value;
            output_fault_state = 1;
          }
          if (output_limit_status == '\x01') {
            output_ramp_target = output_ramp_value;
            output_fault_state = 0;
          }
          working_value_ptr = &output_setpoint;
          output_setpoint = output_ramp_target * 100;
          pid_cached_output = *working_value_ptr;
          pid_accumulator = output_setpoint;
          pid_error_current = 0;
          pid_error_previous_term = 0;
          if ((output_current_difference * OUTPUT_RAMP_TARGET_SCALE_X100) / 100 +
                  OUTPUT_RAMP_TARGET_OFFSET <
              output_ramp_target) {
            output_run_state = 5;
          }
          if ((parameter_voltage_limit <= adc_voltage_output) &&
              (parameter_voltage_limit <= parameter_voltage_range)) {
            output_run_state = 5;
          }
          if (adc_gain_b_output < adc_field_output_scaled) {
            output_run_state = 5;
          }
        }
        if (output_run_state == 5) {

          output_fault_state = 0;
          working_value_ptr = &output_state_aux_b;
          if ((adc_voltage_output < parameter_voltage_limit) ||
              (output_reference_average <= adc_field_output)) {
            output_state_aux_b = output_state_aux_b + 1;
            if (OUTPUT_STABILITY_THRESHOLD < *working_value_ptr) {
              *working_value_ptr = 0;
              output_state_aux_a = 2;
              adc_field_output_scaled = adc_field_output_scaled;
              output_phase_mode = '\0';
            }
          } else {
            output_state_aux_a = 1;
            output_state_aux_b = 0;
          }
          working_value_ptr = &output_state_aux_c;
          if (output_reference_average < output_current_limited) {
            output_state_aux_c = output_state_aux_c + 1;
            if (10 < *working_value_ptr) {
              *working_value_ptr = 0;
              output_state_aux_a = 0;
              adc_field_output_scaled = adc_field_output_scaled;
              output_phase_mode = '\0';
            }
          } else {
            output_state_aux_c = 0;
          }
          if (((output_current_limited <= output_reference_average) &&
               (parameter_voltage_limit <= parameter_voltage_range)) &&
              (output_state_aux_a == 2)) {
            output_reference_average = output_current_limited;
            working_value_ptr = &output_current_limited;
            output_current_limited = output_current_limited + 1;
            if (OUTPUT_CURRENT_LIMIT_MAX < *working_value_ptr) {
              output_current_limited = OUTPUT_CURRENT_LIMIT_MAX;
            }
            adc_field_output_scaled = adc_field_output_scaled;
            output_phase_mode = '\0';
          }
          if (((parameter_voltage_limit <= parameter_voltage_range) && (output_state_aux_a == 1)) &&
              (parameter_current_range < parameter_voltage_range)) {
            pid_divisor_source = 1;
            if (output_phase_mode != '\x01') {
              output_phase_mode = '\x01';
              output_current_limited = adc_field_output_scaled;
            }
            if (output_current_limited < 2) {
              output_current_limited = 1;
            }
            output_reference_average = parameter_voltage_limit;
            adc_field_output_scaled = adc_voltage_output_scaled;
          }
          if (((adc_field_output_scaled <= output_reference_average) &&
               (parameter_voltage_limit <= parameter_voltage_range)) &&
              ((output_state_aux_a == 1 && (parameter_voltage_range <= parameter_current_range)))) {
            pid_divisor_source = 1;
            if (output_phase_mode != '\x01') {
              output_phase_mode = '\x01';
              output_current_limited = adc_field_output_scaled;
            }
            if (output_current_limited < 2) {
              output_current_limited = 1;
            }
            output_reference_average = parameter_voltage_limit;
            adc_field_output_scaled = adc_voltage_output_scaled;
          }
          if (((adc_field_output < 2) && (parameter_voltage_limit <= parameter_voltage_range)) &&
              (output_state_aux_a == 1)) {
            pid_divisor_source = 1;
            if (output_phase_mode != '\x01') {
              output_phase_mode = '\x01';
              output_current_limited = adc_field_output_scaled;
            }
            if (output_current_limited < 2) {
              output_current_limited = 1;
            }
            output_reference_average = parameter_voltage_limit;
            adc_field_output_scaled = adc_voltage_output_scaled;
          }
          working_value_ptr = &output_feedback_delta;
          if (((adc_field_output_raw < 5) && (output_soft_start_state == '\x01')) &&
              (parameter_feedback_mode == '\x01')) {
            output_feedback_delta = output_feedback_delta + 1;
            if (OUTPUT_FEEDBACK_LOSS_TICKS < *working_value_ptr) {
              output_fault_flags = output_fault_flags | FAULT_FEEDBACK_LOSS;
            }
          } else {
            output_feedback_delta = 0;
          }
          closed_loop_output =
              closed_loop_compute_throttled(output_reference_average, adc_field_output_scaled,
                                            parameter_active_gain_a, parameter_active_gain_b);
          output_setpoint = closed_loop_output;
        }
        if (((uint32_t)(output_upper_limit * OUTPUT_ANGLE_SCALE_X100) < output_setpoint ||
             output_upper_limit * OUTPUT_ANGLE_SCALE_X100 - output_setpoint == 0) &&
            (output_protection_mode == '\0')) {
          output_setpoint = output_upper_limit * OUTPUT_ANGLE_SCALE_X100;
        }
        if ((output_setpoint <= (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100)) &&
            (output_protection_mode == '\0')) {
          output_setpoint = output_lower_limit * OUTPUT_ANGLE_SCALE_X100;
        }
      }
      working_value_ptr = &output_state_aux_e;
      if (parameter_control_mode == '\x02') {

        output_state_aux_e = adc_output_reference;
        constant_voltage_output_ptr = &output_current_difference;
        output_current_difference = *working_value_ptr % 10000;
        if (1000 < *constant_voltage_output_ptr) {
          *constant_voltage_output_ptr = 1000;
        }
        if (output_current_difference < 10) {
          output_current_difference = 10;
        }
        if (output_run_state == 0) {
          output_run_state = 4;
        }
        if (output_run_state == 4) {
          if (parameter_soft_start_time == 0) {
            output_run_state = 5;
          }
          working_word_ptr = &output_ramp_counter;
          output_ramp_counter =
              (int)(((uint64_t)(OUTPUT_TRIGGER_PERIOD -
                                (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100) / 100) /
                     OUTPUT_FREQUENCY_DIVISOR) /
                    (uint64_t)parameter_soft_start_time);
          output_ramp_value = output_ramp_value + *working_word_ptr;
          if (output_limit_status == '\0') {
            output_ramp_target =
                (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100) / 100 + output_ramp_value;
            output_fault_state = 1;
          }
          if (output_limit_status == '\x01') {
            output_ramp_target = output_ramp_value;
            output_fault_state = 0;
          }
          working_value_ptr = &output_setpoint;
          output_setpoint = output_ramp_target * 100;
          if (*working_value_ptr < 10) {
            *working_value_ptr = 10;
          }
          if ((output_current_difference * OUTPUT_RAMP_TARGET_SCALE_X100) / 100 +
                  OUTPUT_RAMP_TARGET_OFFSET <
              output_ramp_target) {
            output_run_state = 5;
          }
        }
        if (output_run_state == 5) {
          output_fault_state = 0;
          working_value_ptr = &output_ramp_target;
          output_ramp_target = (output_current_difference * OUTPUT_RAMP_TARGET_SCALE_X100) / 100 +
                               OUTPUT_RAMP_TARGET_OFFSET;
          output_setpoint = *working_value_ptr * 100;
        }
        if (((uint32_t)(output_upper_limit * OUTPUT_ANGLE_SCALE_X100) < output_setpoint ||
             output_upper_limit * OUTPUT_ANGLE_SCALE_X100 - output_setpoint == 0) &&
            (output_protection_mode == '\0')) {
          *(volatile int *)&output_setpoint = output_upper_limit * OUTPUT_ANGLE_SCALE_X100;
        }
        if ((*(volatile uint32_t *)&output_setpoint <=
             (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100)) &&
            (output_protection_mode == '\0')) {
          *(volatile int *)&output_setpoint = output_lower_limit * OUTPUT_ANGLE_SCALE_X100;
        }
      }
    }
    if (((parameter_output_mode == '\0') && (*(volatile int *)&output_run_state != 0)) &&
        (run_request == '\x01')) {
      /* —— 运行联锁解除：全部输出复位 —— */
      /* 联锁解除条件由运行请求信号与输出模式共同决定，故障状态不参与该判断。 */
      board_outputs_set_safe();
      *(volatile uint32_t *)&output_ramp_counter = 0;
      *(volatile uint32_t *)&output_ramp_value = 0;
      *(volatile uint32_t *)&output_ramp_target = 0;
      *(volatile uint32_t *)&output_setpoint = 0;
      bsp_gpio_p0_22_set(0);
      bsp_gpio_p1_22_set(0);
      *(volatile uint32_t *)&output_run_state = 0;
      output_limit_status = 0;
    }
    if (((parameter_output_mode == '\0') && (*(volatile int *)&output_run_state != 0)) ||
        (adc_output_reference < 10)) {
      /* —— 停机斜坡（逐拍降频）—— */
      if (*(volatile int *)&output_run_state == 5) {
        *(volatile uint32_t *)&output_run_state = 4;
        *(volatile uint32_t *)&output_ramp_value = *(volatile uint32_t *)&output_setpoint / 100;
      }
      ramp_counter_ptr = &output_ramp_counter;
      if (parameter_soft_stop_time == 0) {
        board_outputs_set_safe();
        *(volatile uint32_t *)&output_ramp_counter = 0;
        *(volatile uint32_t *)&output_ramp_value = 0;
        *(volatile uint32_t *)&output_ramp_target = 0;
        *(volatile uint32_t *)&output_setpoint = 0;
        if (parameter_output_mode == '\0') {
          bsp_gpio_p0_22_set(0);
          bsp_gpio_p1_22_set(0);
        }
        *(volatile uint32_t *)&output_run_state = 0;
        output_limit_status = 0;
      } else {
        *(volatile int *)&output_ramp_counter =
            (int)(((uint64_t)(OUTPUT_TRIGGER_PERIOD -
                              (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100) / 100) /
                   OUTPUT_FREQUENCY_DIVISOR) /
                  (uint64_t)parameter_soft_stop_time);
        if (*(volatile uint32_t *)ramp_counter_ptr < *(volatile uint32_t *)&output_ramp_value) {
          *(volatile uint32_t *)&output_run_state = 4;
          if (output_fault_state == '\0') {
            output_limit_status = 1;
          }
          *(volatile int *)&output_ramp_value =
              *(volatile int *)&output_ramp_value - *(volatile int *)&output_ramp_counter;
          if (output_fault_state == '\x01') {
            *(volatile uint32_t *)&output_ramp_target =
                (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100) / 100 +
                *(volatile int *)&output_ramp_value;
          }
          if (output_fault_state == '\0') {
            *(volatile uint32_t *)&output_ramp_target = *(volatile uint32_t *)&output_ramp_value;
          }
          *(volatile int *)&output_setpoint = *(volatile int *)&output_ramp_target * 100;
          if (((uint32_t)(output_upper_limit * OUTPUT_ANGLE_SCALE_X100) <
                   *(volatile uint32_t *)&output_setpoint ||
               output_upper_limit * OUTPUT_ANGLE_SCALE_X100 -
                       *(volatile uint32_t *)&output_setpoint ==
                   0) &&
              (output_protection_mode == '\0')) {
            *(volatile int *)&output_setpoint = output_upper_limit * OUTPUT_ANGLE_SCALE_X100;
          }
          if ((*(volatile uint32_t *)&output_setpoint <=
               (uint32_t)(output_lower_limit * OUTPUT_ANGLE_SCALE_X100)) &&
              (output_protection_mode == '\0')) {
            board_outputs_set_safe();
            *(volatile uint32_t *)&output_ramp_counter = 0;
            *(volatile uint32_t *)&output_ramp_value = 0;
            *(volatile uint32_t *)&output_ramp_target = 0;
            *(volatile uint32_t *)&output_setpoint = 0;
            if (parameter_output_mode == '\0') {
              bsp_gpio_p0_22_set(0);
              bsp_gpio_p1_22_set(0);
            }
            *(volatile uint32_t *)&output_run_state = 0;
            output_limit_status = 0;
          }
        } else {
          board_outputs_set_safe();
          *(volatile uint32_t *)&output_ramp_counter = 0;
          *(volatile uint32_t *)&output_ramp_value = 0;
          *(volatile uint32_t *)&output_ramp_target = 0;
          *(volatile uint32_t *)&output_setpoint = 0;
          if (parameter_output_mode == '\0') {
            bsp_gpio_p0_22_set(0);
            bsp_gpio_p1_22_set(0);
          }
          *(volatile uint32_t *)&output_run_state = 0;
          output_limit_status = 0;
        }
      }
    }
  }
  return;
}

/* 运行/停机预设（cfg_word=1 → 启动；=0 → 停机复位输出） */
void output_run_stop_preset(void) {
  if (parameter_output_mode == '\x01') {
    *(volatile int *)&output_setpoint = output_ramp_table_ptr[OUTPUT_RAMP_PRESET_INDEX] * 100;
    *(volatile uint32_t *)&output_run_state = 5;
  }
  if (parameter_output_mode == '\0') {
    *(volatile uint32_t *)&output_setpoint = *output_ramp_table_ptr;
    *(volatile uint32_t *)&output_run_state = 0;
    bsp_gpio_p0_22_set(0);
    bsp_gpio_p1_22_set(0);
  }
  return;
}
