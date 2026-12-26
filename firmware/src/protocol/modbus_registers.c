/* Modbus 保持寄存器描述表与读写实现。
 * 表下标 = 协议寄存器地址（MODBUS_REG_*）减 1。 */

#include <stdint.h>
#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "protocol/modbus.h"

typedef struct {
  uint8_t profile;
  volatile uint8_t *gain_a;
  volatile uint8_t *gain_b;
} modbus_pid_profile_desc_t;

static const modbus_pid_profile_desc_t modbus_pid_profiles[] = {
    {1, &parameter_profile1_gain_a, &parameter_profile1_gain_b},
    {2, &parameter_profile2_gain_a, &parameter_profile2_gain_b},
    {3, &parameter_profile3_gain_a, &parameter_profile3_gain_b},
    {4, &parameter_profile4_gain_a, &parameter_profile4_gain_b}};

static const modbus_register_desc_t modbus_read_register_table[MODBUS_READ_REGISTER_COUNT] = {
    /* 参数区：协议寄存器 0x01-0x1A */
    [MODBUS_REG_CONTROL_MODE - 1] = {&parameter_control_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_VOLTAGE_RANGE - 1] = {&parameter_voltage_range, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_RANGE - 1] = {&parameter_current_range, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_TRANSFORMER_RATIO - 1] = {&parameter_transformer_ratio, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_VOLTAGE_LIMIT - 1] = {&parameter_voltage_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_LIMIT - 1] = {&parameter_current_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_SOFT_START_TIME - 1] = {&parameter_soft_start_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_SOFT_STOP_TIME - 1] = {&parameter_soft_stop_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_LIMIT - 1] = {&parameter_phase_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_MASTER_SLAVE_OFFSET - 1] = {&parameter_master_slave_offset, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_CONTROL_METHOD - 1] = {&parameter_control_method, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_START_MODE - 1] = {&parameter_start_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_OVERVOLTAGE_LIMIT - 1] = {&parameter_overvoltage_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OVERVOLTAGE_TIME - 1] = {&parameter_overvoltage_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_UNDERVOLTAGE_LIMIT - 1] = {&parameter_undervoltage_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_UNDERVOLTAGE_TIME - 1] = {&parameter_undervoltage_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_IF_OVERLOAD_LIMIT - 1] = {&parameter_if_overload_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_IF_OVERLOAD_TIME - 1] = {&parameter_if_overload_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_CT_OVERLOAD_LIMIT - 1] = {&parameter_ct_overload_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CT_OVERLOAD_TIME - 1] = {&parameter_ct_overload_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_LOSS_ENABLE - 1] = {&parameter_phase_loss_enable, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_BALANCE - 1] = {&parameter_phase_balance, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PID_PROFILE - 1] = {&modbus_pid_selection_ptr_val, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PID_PROFILE4_GAIN_A - 1] = {&parameter_active_gain_a, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PID_PROFILE4_GAIN_B - 1] = {&parameter_active_gain_b, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_CALIB - 1] = {&parameter_phase_calib, PARAMETER_STORAGE_BYTE},
    /* 保留区和运行状态：协议寄存器 0x1B-0x2E */
    [MODBUS_REG_CURRENT_CALIBRATION_A_ALIAS - 1] = {0, 0},
    [MODBUS_REG_CURRENT_CALIBRATION_B_ALIAS - 1] = {0, 0},
    [MODBUS_REG_CURRENT_CALIBRATION_C_ALIAS - 1] = {0, 0},
    [MODBUS_REG_RESERVED_1E - 1] = {0, 0},
    [MODBUS_REG_RESERVED_1F - 1] = {0, 0},
    [MODBUS_REG_RESERVED_20 - 1] = {0, 0},
    [MODBUS_REG_RUNTIME_CURRENT_MINUTE - 1] = {&modbus_runtime_value_a, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUNTIME_CURRENT_HOUR - 1] = {&modbus_runtime_value_b, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUNTIME_TOTAL_MINUTE - 1] = {&modbus_runtime_minutes, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUNTIME_TOTAL_HOUR - 1] = {&modbus_runtime_hours, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_FAULT_FLAGS - 1] = {0, 0},
    [MODBUS_REG_CONFIG_MAGIC_CLEAR - 1] = {0, 0},
    [MODBUS_REG_RUN_STOP_STATE - 1] = {&modbus_run_flag_ptr_val, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_OUTPUT_REFERENCE - 1] = {&adc_output_reference, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_CURRENT_A - 1] = {&adc_output_current_a, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_CURRENT_B - 1] = {&adc_output_current_b, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_CURRENT_C - 1] = {&adc_output_current_c, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_FIELD_OUTPUT - 1] = {&adc_field_output, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_VOLTAGE_OUTPUT - 1] = {&adc_voltage_output, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_AUXILIARY_VALUE - 1] = {&modbus_auxiliary_value, PARAMETER_STORAGE_WORD},
    /* 通信和校准区：协议寄存器 0x2F-0x3F */
    [MODBUS_REG_SLAVE_ADDRESS - 1] = {&communication_slave_address, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_BAUD_INDEX - 1] = {&communication_baud_index, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_FRAME_MODE - 1] = {&communication_frame_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_COMMUNICATION_DETECTION - 1] = {&communication_detection, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_CURRENT_CALIBRATION_A - 1] = {&parameter_current_calibration_a,
                                              PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_CALIBRATION_B - 1] = {&parameter_current_calibration_b,
                                              PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_CALIBRATION_C - 1] = {&parameter_current_calibration_c,
                                              PARAMETER_STORAGE_WORD},
    [MODBUS_REG_FIELD_CALIBRATION - 1] = {&parameter_field_calibration, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_VOLTAGE_CALIBRATION - 1] = {&parameter_voltage_calibration, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_EMERGENCY_STOP - 1] = {&parameter_emergency_stop,
                                       PARAMETER_STORAGE_BYTE}, /* 急停设置 */
    [MODBUS_REG_AUXILIARY_MODE - 1] = {&parameter_auxiliary_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_FEEDBACK_MODE - 1] = {&parameter_feedback_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_INPUT_MODE - 1] = {&parameter_input_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_OUTPUT_PHASE - 1] = {&parameter_output_phase, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_REMOTE_ENABLE - 1] = {&parameter_remote_enable, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_START_PHASE - 1] = {&parameter_start_phase, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_DIVISOR - 1] = {&output_divisor, PARAMETER_STORAGE_WORD}};

/* 按描述符记录的存储宽度读取寄存器值。 */
static uint32_t modbus_read_descriptor_value(const modbus_register_desc_t *descriptor) {
  if (descriptor->storage_width == PARAMETER_STORAGE_BYTE) {
    return *(volatile uint8_t *)descriptor->address;
  }
  return *(volatile uint32_t *)descriptor->address;
}

/* 读取一个保持寄存器：根据控制方式组刷新活动增益，再按寄存器表返回对应值。 */
uint32_t modbus_read_register(uint32_t *out_val, uint32_t reg_addr) {
  uint32_t register_index = reg_addr & 0xFFF;
  uint32_t profile_index;

  modbus_register_index = register_index;
  profile_index = modbus_pid_selection_ptr_val;
  if (profile_index >= 1 && profile_index <= 4) {
    const modbus_pid_profile_desc_t *profile = &modbus_pid_profiles[profile_index - 1];
    parameter_active_gain_a = *profile->gain_a;
    parameter_active_gain_b = *profile->gain_b;
  }

  if ((uint8_t)register_index < MODBUS_READ_REGISTER_COUNT) {
    /* 寄存器号按低 8 位截断后再查表，避免高位影响映射索引。 */
    const modbus_register_desc_t *descriptor = &modbus_read_register_table[(uint8_t)register_index];
    if (descriptor->address == 0) {
      *out_val = 0;
    } else {
      *out_val = modbus_read_descriptor_value(descriptor);
    }
  }
  return 0;
}

static const modbus_register_desc_t modbus_write_register_table[MODBUS_WRITE_REGISTER_COUNT] = {
    /* 参数区：协议寄存器 0x01-0x1A */
    [MODBUS_REG_CONTROL_MODE - 1] = {&parameter_control_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_VOLTAGE_RANGE - 1] = {&parameter_voltage_range, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_RANGE - 1] = {&parameter_current_range, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_TRANSFORMER_RATIO - 1] = {&parameter_transformer_ratio, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_VOLTAGE_LIMIT - 1] = {&parameter_voltage_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_LIMIT - 1] = {&parameter_current_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_SOFT_START_TIME - 1] = {&parameter_soft_start_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_SOFT_STOP_TIME - 1] = {&parameter_soft_stop_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_LIMIT - 1] = {&parameter_phase_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_MASTER_SLAVE_OFFSET - 1] = {&parameter_master_slave_offset, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_CONTROL_METHOD - 1] = {&parameter_control_method, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_START_MODE - 1] = {&parameter_start_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_OVERVOLTAGE_LIMIT - 1] = {&parameter_overvoltage_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OVERVOLTAGE_TIME - 1] = {&parameter_overvoltage_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_UNDERVOLTAGE_LIMIT - 1] = {&parameter_undervoltage_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_UNDERVOLTAGE_TIME - 1] = {&parameter_undervoltage_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_IF_OVERLOAD_LIMIT - 1] = {&parameter_if_overload_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_IF_OVERLOAD_TIME - 1] = {&parameter_if_overload_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_CT_OVERLOAD_LIMIT - 1] = {&parameter_ct_overload_limit, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CT_OVERLOAD_TIME - 1] = {&parameter_ct_overload_time, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_LOSS_ENABLE - 1] = {&parameter_phase_loss_enable, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_BALANCE - 1] = {&parameter_phase_balance, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PID_PROFILE - 1] = {&modbus_pid_selection_ptr_val, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PID_PROFILE4_GAIN_A - 1] = {&parameter_profile4_gain_a, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PID_PROFILE4_GAIN_B - 1] = {&parameter_profile4_gain_b, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_PHASE_CALIB - 1] = {&parameter_phase_calib, PARAMETER_STORAGE_BYTE},
    /* 协议保留/运行区：写入统一落到临时工作槽。 */
    [MODBUS_REG_CURRENT_CALIBRATION_A_ALIAS - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_CALIBRATION_B_ALIAS - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_CALIBRATION_C_ALIAS - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RESERVED_1E - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RESERVED_1F - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RESERVED_20 - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUNTIME_CURRENT_MINUTE - 1] = {&modbus_runtime_value_a, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUNTIME_CURRENT_HOUR - 1] = {&modbus_runtime_value_b, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUNTIME_TOTAL_MINUTE - 1] = {&modbus_runtime_minutes, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUNTIME_TOTAL_HOUR - 1] = {&modbus_runtime_hours, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_FAULT_FLAGS - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CONFIG_MAGIC_CLEAR - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_RUN_STOP_STATE - 1] = {&modbus_run_flag_ptr_val, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_OUTPUT_REFERENCE - 1] = {&adc_output_reference, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_CURRENT_A - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_CURRENT_B - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_OUTPUT_CURRENT_C - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_FIELD_OUTPUT - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_VOLTAGE_OUTPUT - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_AUXILIARY_VALUE - 1] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    /* 通信和校准区：协议寄存器 0x2F-0x3E */
    [MODBUS_REG_SLAVE_ADDRESS - 1] = {&communication_slave_address, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_BAUD_INDEX - 1] = {&communication_baud_index, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_FRAME_MODE - 1] = {&communication_frame_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_COMMUNICATION_DETECTION - 1] = {&communication_detection, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_CURRENT_CALIBRATION_A - 1] = {&parameter_current_calibration_a,
                                              PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_CALIBRATION_B - 1] = {&parameter_current_calibration_b,
                                              PARAMETER_STORAGE_WORD},
    [MODBUS_REG_CURRENT_CALIBRATION_C - 1] = {&parameter_current_calibration_c,
                                              PARAMETER_STORAGE_WORD},
    [MODBUS_REG_FIELD_CALIBRATION - 1] = {&parameter_field_calibration, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_VOLTAGE_CALIBRATION - 1] = {&parameter_voltage_calibration, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_EMERGENCY_STOP - 1] = {&parameter_emergency_stop,
                                       PARAMETER_STORAGE_BYTE}, /* 急停设置 */
    [MODBUS_REG_AUXILIARY_MODE - 1] = {&parameter_auxiliary_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_FEEDBACK_MODE - 1] = {&parameter_feedback_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_INPUT_MODE - 1] = {&parameter_input_mode, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_OUTPUT_PHASE - 1] = {&parameter_output_phase, PARAMETER_STORAGE_BYTE},
    [MODBUS_REG_REMOTE_ENABLE - 1] = {&parameter_remote_enable, PARAMETER_STORAGE_WORD},
    [MODBUS_REG_START_PHASE - 1] = {&parameter_start_phase, PARAMETER_STORAGE_WORD}};

/* 按描述符存储宽度把源值写入目标寄存器参数。 */
static void modbus_write_descriptor(const modbus_register_desc_t *descriptor,
                                    const uint32_t *source_value) {
  if (descriptor->storage_width == PARAMETER_STORAGE_BYTE) {
    *(volatile uint8_t *)descriptor->address = *(const volatile uint8_t *)source_value;
  } else {
    *(volatile uint32_t *)descriptor->address = *source_value;
  }
}

uint32_t modbus_write_registers(uint32_t *src_val, uint32_t reg_addr) {
  uint32_t register_index = reg_addr & 0xFFF;

  modbus_register_index = register_index;
  if ((uint8_t)register_index < MODBUS_WRITE_REGISTER_COUNT) {
    /* 寄存器号按低 8 位截断后再查表，避免高位影响映射索引。 */
    const modbus_register_desc_t *descriptor =
        &modbus_write_register_table[(uint8_t)register_index];
    modbus_write_descriptor(descriptor, src_val);
  }
  return 0;
}
