/* 闭环控制：分段增益选择、PID 计算与节流重算。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "app/closed_loop.h"

/* 位置式 PID（积分）闭环计算：给定 setpoint 与反馈 feedback 求误差，
 * 按误差符号分别用死区三段（上界 / 带内 / 下界）选输出系数；再按控制方式
 * 选分段除数表（误差越大除数越小 → 步进越快）；最后算位置式输出并累加、钳位。
 * 参数：setpoint=给定、feedback=反馈、coef_a/coef_b=PID 系数（写入 PID 工作槽，
 * 具体系数含义待核实）。pid_work 为工作寄存器指针（不同阶段指向不同寄存器，见内联），
 * pid_increment 指向位置增量输出。 */

int closed_loop_compute_pid(int setpoint, int feedback, uint32_t coef_a, uint32_t coef_b) {
  volatile uint32_t *pid_work_ptr;
  volatile uint32_t *pid_increment_ptr;

  pid_coefficient_p = coef_a;
  pid_coefficient_i = coef_b;
  pid_operation_status = 3;
  pid_setpoint = setpoint;                         /* 给定 */
  pid_feedback = feedback;                         /* 反馈 */
  pid_error_oldest = pid_error_previous_term;      /* 上上次误差滚动 */
  pid_error_previous_term = pid_error_current;     /* 上次误差滚动 */
  pid_error_current = pid_setpoint - pid_feedback; /* 当前误差 */
  pid_work_ptr = &pid_error_absolute;
  /* 给定、反馈与死区阈值按有符号数比较；差值使用 uint32_t 运算保留 32 位回绕。 */
  if ((int32_t)pid_feedback <= (int32_t)pid_setpoint) {
    pid_error_absolute = pid_setpoint - pid_feedback; /* 误差（正值路径） */
    if ((int32_t)closed_loop_threshold_upper <= (int32_t)*pid_work_ptr) { /* 误差 ≥ 死区上界 */
      pid_selected_gain = (uint32_t)closed_loop_gain_high;
    }
    if (((int32_t)pid_error_absolute < (int32_t)closed_loop_threshold_upper) &&
        ((int32_t)closed_loop_threshold_lower < (int32_t)pid_error_absolute)) {
      pid_selected_gain = (uint32_t)closed_loop_gain_mid; /* 死区上界内 */
    }
    if ((int32_t)pid_error_absolute <= (int32_t)closed_loop_threshold_lower) {
      pid_selected_gain = (uint32_t)closed_loop_gain_low; /* 误差 ≤ 死区下界 */
    }
  }
  pid_work_ptr = &pid_error_absolute; /* pid_work → 误差值寄存器（负值路径） */
  if ((int32_t)pid_setpoint < (int32_t)pid_feedback) {
    pid_error_absolute = pid_feedback - pid_setpoint; /* 误差（负值路径，绝对值） */
    if ((int32_t)closed_loop_threshold_upper <= (int32_t)*pid_work_ptr) {
      pid_selected_gain = (uint32_t)closed_loop_gain_high;
    }
    if (((int32_t)pid_error_absolute < (int32_t)closed_loop_threshold_upper) &&
        ((int32_t)closed_loop_threshold_lower < (int32_t)pid_error_absolute)) {
      pid_selected_gain = (uint32_t)closed_loop_gain_mid;
    }
    if ((int32_t)pid_error_absolute <= (int32_t)closed_loop_threshold_lower) {
      pid_selected_gain = (uint32_t)closed_loop_gain_low;
    }
  }
  if (parameter_control_mode == '\0') {
    /* —— 通道 1 分段除数表（误差越大除数越小 → 步进越快）—— */
    if (parameter_voltage_range < 0xdc) {
      pid_divisor = 8;
    }
    if ((0xdb < parameter_voltage_range) && (parameter_voltage_range < 0x226)) {
      pid_divisor = 0xf;
    }
    if ((0x225 < parameter_voltage_range) && (parameter_voltage_range < 1000)) {
      pid_divisor = 0x1e;
    }
    if ((999 < parameter_voltage_range) && (parameter_voltage_range < 0x5dc)) {
      pid_divisor = 0x2a;
    }
    if ((0x5db < parameter_voltage_range) && (parameter_voltage_range < 2000)) {
      pid_divisor = 0x37;
    }
    if ((1999 < parameter_voltage_range) && (parameter_voltage_range < 0x9c4)) {
      pid_divisor = 0x50;
    }
    if ((0x9c3 < parameter_voltage_range) && (parameter_voltage_range < 3000)) {
      pid_divisor = 100;
    }
    if ((2999 < parameter_voltage_range) && (parameter_voltage_range < 4000)) {
      pid_divisor = 0x78;
    }
    if ((3999 < parameter_voltage_range) && (parameter_voltage_range < 5000)) {
      pid_divisor = 0x96;
    }
    if ((4999 < parameter_voltage_range) && (parameter_voltage_range < OUTPUT_RANGE_MAX)) {
      pid_divisor = 0xb4;
    }
    if (pid_divisor_source == 1) {
      /* 通道 1 的备用误差区间除数表。 */
      if (parameter_current_range < 0xdc) {
        pid_divisor = 8;
      }
      if ((0xdb < parameter_current_range) && (parameter_current_range < 0x226)) {
        pid_divisor = 0xf;
      }
      if ((0x225 < parameter_current_range) && (parameter_current_range < 1000)) {
        pid_divisor = 0x1e;
      }
      if ((999 < parameter_current_range) && (parameter_current_range < 0x5dc)) {
        pid_divisor = 0x2a;
      }
      if ((0x5db < parameter_current_range) && (parameter_current_range < 2000)) {
        pid_divisor = 0x37;
      }
      if ((1999 < parameter_current_range) && (parameter_current_range < 0x9c4)) {
        pid_divisor = 0x50;
      }
      if ((0x9c3 < parameter_current_range) && (parameter_current_range < 3000)) {
        pid_divisor = 100;
      }
      if ((2999 < parameter_current_range) && (parameter_current_range < 4000)) {
        pid_divisor = 0x78;
      }
      if ((3999 < parameter_current_range) && (parameter_current_range < 5000)) {
        pid_divisor = 0x96;
      }
      if ((4999 < parameter_current_range) && (parameter_current_range < OUTPUT_RANGE_MAX)) {
        pid_divisor = 0xb4;
      }
    }
  }
  if (parameter_control_mode == '\x01') {
    /* 通道 2 分段除数表（误差越大除数越小，步进越快）。 */
    if (parameter_current_range < 0xdc) {
      pid_divisor = 8;
    }
    if ((0xdb < parameter_current_range) && (parameter_current_range < 0x226)) {
      pid_divisor = 0xf;
    }
    if ((0x225 < parameter_current_range) && (parameter_current_range < 1000)) {
      pid_divisor = 0x1e;
    }
    if ((999 < parameter_current_range) && (parameter_current_range < 0x5dc)) {
      pid_divisor = 0x2a;
    }
    if ((0x5db < parameter_current_range) && (parameter_current_range < 2000)) {
      pid_divisor = 0x37;
    }
    if ((1999 < parameter_current_range) && (parameter_current_range < 0x9c4)) {
      pid_divisor = 0x50;
    }
    if ((0x9c3 < parameter_current_range) && (parameter_current_range < 3000)) {
      pid_divisor = 100;
    }
    if ((2999 < parameter_current_range) && (parameter_current_range < 4000)) {
      pid_divisor_channel_2 = 0x78;
    }
    if ((3999 < parameter_current_range) && (parameter_current_range < 5000)) {
      pid_divisor_channel_2 = 0x96;
    }
    if ((4999 < parameter_current_range) && (parameter_current_range < OUTPUT_RANGE_MAX)) {
      pid_divisor_channel_2 = 0xb4;
    }
    if (pid_divisor_source_ch2 == 1) {
      if (parameter_voltage_range < 0xdc) {
        pid_divisor_channel_2 = 8;
      }
      if ((0xdb < parameter_voltage_range) && (parameter_voltage_range < 0x226)) {
        pid_divisor_channel_2 = 0xf;
      }
      if ((0x225 < parameter_voltage_range) && (parameter_voltage_range < 1000)) {
        pid_divisor_channel_2 = 0x1e;
      }
      if ((999 < parameter_voltage_range) && (parameter_voltage_range < 0x5dc)) {
        pid_divisor_channel_2 = 0x2a;
      }
      if ((0x5db < parameter_voltage_range) && (parameter_voltage_range < 2000)) {
        pid_divisor_channel_2 = 0x37;
      }
      if ((1999 < parameter_voltage_range) && (parameter_voltage_range < 0x9c4)) {
        pid_divisor_channel_2 = 0x50;
      }
      if ((0x9c3 < parameter_voltage_range) && (parameter_voltage_range < 3000)) {
        pid_divisor_channel_2 = 100;
      }
      if ((2999 < parameter_voltage_range) && (parameter_voltage_range < 4000)) {
        pid_divisor_channel_2 = 0x78;
      }
      if ((3999 < parameter_voltage_range) && (parameter_voltage_range < 5000)) {
        pid_divisor_channel_2 = 0x96;
      }
      if ((4999 < parameter_voltage_range) && (parameter_voltage_range < OUTPUT_RANGE_MAX)) {
        pid_divisor_channel_2 = 0xb4;
      }
    }
  }
  if (parameter_control_mode == '\x02') {
    pid_divisor_channel_2 = 0x46; /* 控制方式 2：固定除数 0x46 */
  }
  pid_work_ptr = &pid_gain_register;
  pid_gain_register = 1;
  pid_increment_ptr = &pid_output_increment;
  pid_output_increment =
      /* 位置式 PID 分子：三项分别对应比例、积分、微分贡献。
       * 误差链全程使用有符号 32 位算术（误差、历史误差与末段除法/钳位），
       * 避免负误差按无符号解释时方向翻转或输出越界。 */
      (int32_t)((int32_t)pid_coefficient_d * (int32_t)pid_selected_gain * 10 *
                    ((int32_t)pid_error_current + (int32_t)pid_error_previous_term * -2 +
                     (int32_t)pid_error_oldest) +
                (int32_t)pid_coefficient_p * (int32_t)pid_selected_gain * 2 *
                    (int32_t)pid_error_current +
                ((int32_t)pid_error_current - (int32_t)pid_error_previous_term) *
                    (int32_t)pid_coefficient_i * (int32_t)*pid_work_ptr *
                    (int32_t)pid_selected_gain * 2) /
      (int32_t)pid_divisor_channel_2; /* 除以本次选定的除数（误差区间除数表） */
  pid_work_ptr = &pid_accumulator;
  pid_accumulator = pid_accumulator + *pid_increment_ptr; /* 位置式累加（补码加，位结果一致） */
  if ((int32_t)pid_accumulator_max < (int32_t)*pid_work_ptr) { /* 上限钳位（按有符号数比较）。 */
    pid_accumulator = pid_accumulator_max;
  }
  if ((int32_t)pid_accumulator < (int32_t)pid_accumulator_min) { /* 下限钳位（按有符号数比较）。 */
    pid_accumulator = pid_accumulator_min;
  }
  return pid_accumulator;
}

/* 节流包装：重算计数器回绕时执行 PID 计算并更新缓存，其余调用直接返回上次结果。 */
uint32_t closed_loop_compute_throttled(uint32_t setpoint, uint32_t feedback, uint32_t coef_a,
                                       uint32_t coef_b) {
  volatile uint32_t *recalculation_counter_ptr;
  uint32_t result;

  recalculation_counter_ptr = &pid_recalculate_counter;
  pid_recalculate_counter = pid_recalculate_counter + 1;
  if (*recalculation_counter_ptr != 0) {
    *recalculation_counter_ptr = 0;
    result = closed_loop_compute_pid(setpoint, feedback, coef_a, coef_b);
    pid_cached_output = result;
  }
  return pid_cached_output;
}
