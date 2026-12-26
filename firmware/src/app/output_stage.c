/* 输出级：SCR 触发角计算、保护、软起停、停机斜坡与外部中断处理。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "bsp/gpio.h"
#include "drivers/timer.h"
#include "app/output_stage.h"
#include "app/closed_loop.h"

/* 过压保护检测：电压超过阈值并持续设定时间后置位过压故障标志。 */
static void output_check_overvoltage(void) {
  if ((parameter_overvoltage_limit == 0) || (adc_voltage_output <= parameter_overvoltage_limit)) {
    output_overvoltage_counter = 0;
  } else {
    output_overvoltage_counter = output_overvoltage_counter + 1;
    if ((uint32_t)parameter_overvoltage_time * OUTPUT_PROTECTION_TIME_SCALE <
        output_overvoltage_counter) {
      output_overvoltage_counter = 0;
      output_fault_flags = output_fault_flags | FAULT_OVERVOLTAGE; /* 过压故障标志 */
    }
  }
}

static void output_check_undervoltage(void) {
  if ((parameter_undervoltage_limit == 0) || (parameter_undervoltage_limit <= adc_voltage_output)) {
    output_undervoltage_counter = 0;
  } else {
    output_undervoltage_counter = output_undervoltage_counter + 1;
    if ((uint32_t)parameter_undervoltage_time * OUTPUT_PROTECTION_TIME_SCALE <
        output_undervoltage_counter) {
      output_undervoltage_counter = 0;
      output_fault_flags = output_fault_flags | FAULT_UNDERVOLTAGE; /* 欠压故障标志 */
    }
  }
}

/* 缺相/电流不平衡保护：按不同不平衡程度分级延时置位故障标志。 */
static void output_check_phase_imbalance(void) {
  if (parameter_if_overload_limit != 0) {
    output_phase_imbalance_counter = output_phase_imbalance_counter + 1;
    if (adc_field_output < parameter_if_overload_limit) {
      output_phase_imbalance_counter = 0;
    }
    if ((parameter_if_overload_limit <= adc_field_output) &&
        ((uint32_t)parameter_if_overload_time * OUTPUT_PROTECTION_TIME_SCALE <
         output_phase_imbalance_counter)) {
      output_fault_flags = output_fault_flags | FAULT_PHASE_IMBALANCE;
    }
    if (((parameter_if_overload_limit * 0xf) / 10 < adc_field_output) &&
        ((uint32_t)parameter_if_overload_time * 0x14 < output_phase_imbalance_counter)) {
      output_fault_flags = output_fault_flags | FAULT_PHASE_IMBALANCE;
    }
    if ((parameter_if_overload_limit * 2 < adc_field_output) &&
        ((uint32_t)parameter_if_overload_time * 10 < output_phase_imbalance_counter)) {
      output_fault_flags = output_fault_flags | FAULT_PHASE_IMBALANCE;
    }
    if (((parameter_if_overload_limit * 0x19) / 10 < adc_field_output) &&
        ((uint32_t)parameter_if_overload_time * 5 < output_phase_imbalance_counter)) {
      output_fault_flags = output_fault_flags | FAULT_SEVERE_PHASE_IMBALANCE;
    }
    if ((parameter_if_overload_limit * 3 < adc_field_output) &&
        ((uint32_t)parameter_if_overload_time * 2 < output_phase_imbalance_counter)) {
      output_fault_flags = output_fault_flags | FAULT_SEVERE_PHASE_IMBALANCE;
    }
    if (((parameter_if_overload_limit * 0x23) / 10 < adc_field_output) &&
        (1 < output_phase_imbalance_counter)) {
      output_fault_flags = output_fault_flags | FAULT_SEVERE_PHASE_IMBALANCE;
    }
  }
}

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
        output_ramp_divisor = parameter_current_range / 0xf; /* 周期/15 换算 */
      }
      if (parameter_control_mode == '\x01') {
        output_ramp_divisor = parameter_voltage_range / 0xf;
      }
      if (parameter_control_mode == '\x02') {
        output_current_scale = (parameter_current_limit * 1000) / parameter_current_range;
        output_ramp_divisor = parameter_current_range / 0xf;
      }
    }
    if ((parameter_output_mode == '\x01') && (9 < adc_output_reference)) {

      output_check_overvoltage();

      output_check_undervoltage();

      output_check_phase_imbalance();
      working_value_ptr = &output_protection_counter;
      output_protection_counter = output_protection_counter + 1;
      if (0x5dc < *working_value_ptr) { /* 1500 拍 → 欠压/锁定标志 */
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
          if ((output_current_difference * 0x2f8) / 100 + 0xedd <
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
            if (6000 < *working_value_ptr) {
              output_current_limited = 6000;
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
            if (100 < *working_value_ptr) {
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
          if ((output_current_difference * 0x2f8) / 100 + 0xedd < output_ramp_target) {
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
            if (6000 < *working_value_ptr) {
              output_current_limited = 6000;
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
            if (100 < *working_value_ptr) {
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
          if ((output_current_difference * 0x2f8) / 100 + 0xedd < output_ramp_target) {
            output_run_state = 5;
          }
        }
        if (output_run_state == 5) {
          output_fault_state = 0;
          working_value_ptr = &output_ramp_target;
          output_ramp_target = (output_current_difference * 0x2f8) / 100 + 0xedd;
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
    *(volatile int *)&output_setpoint = output_ramp_table_ptr[0xfa] * 100;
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
