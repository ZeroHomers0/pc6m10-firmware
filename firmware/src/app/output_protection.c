/* 输出保护检查：过压、欠压与缺相/不平衡保护。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "bsp/gpio.h"
#include "drivers/timer.h"
#include "app/output_stage.h"
#include "app/closed_loop.h"
#include "app/output_internal.h"

/* 过压保护检测：电压超过阈值并持续设定时间后置位过压故障标志。 */
void output_check_overvoltage(void) {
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

void output_check_undervoltage(void) {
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
void output_check_phase_imbalance(void) {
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
