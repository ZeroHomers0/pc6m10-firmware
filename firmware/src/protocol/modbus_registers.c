/* Modbus 保持寄存器描述表与读写实现。
 * 描述表下标对应协议寄存器低 8 位减 1；例如下标 0x37 对应寄存器 0x1038。 */

#include <stdint.h>
#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "protocol/modbus.h"

enum { MODBUS_READ_REGISTER_COUNT = 0x3F, MODBUS_WRITE_REGISTER_COUNT = 0x3E };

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
    /* 参数区 0x00-0x19 */
    [0x00] = {&parameter_control_mode, PARAMETER_STORAGE_BYTE},
    [0x01] = {&parameter_voltage_range, PARAMETER_STORAGE_WORD},
    [0x02] = {&parameter_current_range, PARAMETER_STORAGE_WORD},
    [0x03] = {&parameter_transformer_ratio, PARAMETER_STORAGE_WORD},
    [0x04] = {&parameter_voltage_limit, PARAMETER_STORAGE_WORD},
    [0x05] = {&parameter_current_limit, PARAMETER_STORAGE_WORD},
    [0x06] = {&parameter_soft_start_time, PARAMETER_STORAGE_BYTE},
    [0x07] = {&parameter_soft_stop_time, PARAMETER_STORAGE_BYTE},
    [0x08] = {&parameter_phase_limit, PARAMETER_STORAGE_WORD},
    [0x09] = {&parameter_master_slave_offset, PARAMETER_STORAGE_BYTE},
    [0x0A] = {&parameter_control_method, PARAMETER_STORAGE_BYTE},
    [0x0B] = {&parameter_start_mode, PARAMETER_STORAGE_BYTE},
    [0x0C] = {&parameter_overvoltage_limit, PARAMETER_STORAGE_WORD},
    [0x0D] = {&parameter_overvoltage_time, PARAMETER_STORAGE_BYTE},
    [0x0E] = {&parameter_undervoltage_limit, PARAMETER_STORAGE_WORD},
    [0x0F] = {&parameter_undervoltage_time, PARAMETER_STORAGE_BYTE},
    [0x10] = {&parameter_if_overload_limit, PARAMETER_STORAGE_WORD},
    [0x11] = {&parameter_if_overload_time, PARAMETER_STORAGE_BYTE},
    [0x12] = {&parameter_ct_overload_limit, PARAMETER_STORAGE_WORD},
    [0x13] = {&parameter_ct_overload_time, PARAMETER_STORAGE_BYTE},
    [0x14] = {&parameter_phase_loss_enable, PARAMETER_STORAGE_BYTE},
    [0x15] = {&parameter_phase_balance, PARAMETER_STORAGE_BYTE},
    [0x16] = {&modbus_pid_selection_ptr_val, PARAMETER_STORAGE_BYTE},
    [0x17] = {&parameter_active_gain_a, PARAMETER_STORAGE_BYTE},
    [0x18] = {&parameter_active_gain_b, PARAMETER_STORAGE_BYTE},
    [0x19] = {&parameter_phase_calib, PARAMETER_STORAGE_BYTE},
    /* 保留区和运行状态 0x1A-0x2D */
    [0x1A] = {0, 0},
    [0x1B] = {0, 0},
    [0x1C] = {0, 0},
    [0x1D] = {0, 0},
    [0x1E] = {0, 0},
    [0x1F] = {0, 0},
    [0x20] = {&modbus_runtime_value_a, PARAMETER_STORAGE_WORD},
    [0x21] = {&modbus_runtime_value_b, PARAMETER_STORAGE_WORD},
    [0x22] = {&modbus_runtime_minutes, PARAMETER_STORAGE_WORD},
    [0x23] = {&modbus_runtime_hours, PARAMETER_STORAGE_WORD},
    [0x24] = {0, 0},
    [0x25] = {0, 0},
    [0x26] = {&modbus_run_flag_ptr_val, PARAMETER_STORAGE_BYTE},
    [0x27] = {&adc_output_reference, PARAMETER_STORAGE_WORD},
    [0x28] = {&adc_output_current_a, PARAMETER_STORAGE_WORD},
    [0x29] = {&adc_output_current_b, PARAMETER_STORAGE_WORD},
    [0x2A] = {&adc_output_current_c, PARAMETER_STORAGE_WORD},
    [0x2B] = {&adc_field_output, PARAMETER_STORAGE_WORD},
    [0x2C] = {&adc_voltage_output, PARAMETER_STORAGE_WORD},
    [0x2D] = {&modbus_auxiliary_value, PARAMETER_STORAGE_WORD},
    /* 通信和校准区 0x2E-0x3E */
    [0x2E] = {&communication_slave_address, PARAMETER_STORAGE_BYTE},
    [0x2F] = {&communication_baud_index, PARAMETER_STORAGE_WORD},
    [0x30] = {&communication_frame_mode, PARAMETER_STORAGE_BYTE},
    [0x31] = {&communication_detection, PARAMETER_STORAGE_BYTE},
    [0x32] = {&parameter_current_calibration_a, PARAMETER_STORAGE_WORD},
    [0x33] = {&parameter_current_calibration_b, PARAMETER_STORAGE_WORD},
    [0x34] = {&parameter_current_calibration_c, PARAMETER_STORAGE_WORD},
    [0x35] = {&parameter_field_calibration, PARAMETER_STORAGE_WORD},
    [0x36] = {&parameter_voltage_calibration, PARAMETER_STORAGE_WORD},
    [0x37] = {&parameter_emergency_stop, PARAMETER_STORAGE_BYTE}, /* 寄存器 0x1038：急停设置 */
    [0x38] = {&parameter_auxiliary_mode, PARAMETER_STORAGE_BYTE},
    [0x39] = {&parameter_feedback_mode, PARAMETER_STORAGE_BYTE},
    [0x3A] = {&parameter_input_mode, PARAMETER_STORAGE_BYTE},
    [0x3B] = {&parameter_output_phase, PARAMETER_STORAGE_BYTE},
    [0x3C] = {&parameter_remote_enable, PARAMETER_STORAGE_WORD},
    [0x3D] = {&parameter_start_phase, PARAMETER_STORAGE_WORD},
    [0x3E] = {&output_divisor, PARAMETER_STORAGE_WORD}};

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
    /* 参数区 0x00-0x19 */
    [0x00] = {&parameter_control_mode, PARAMETER_STORAGE_BYTE},
    [0x01] = {&parameter_voltage_range, PARAMETER_STORAGE_WORD},
    [0x02] = {&parameter_current_range, PARAMETER_STORAGE_WORD},
    [0x03] = {&parameter_transformer_ratio, PARAMETER_STORAGE_WORD},
    [0x04] = {&parameter_voltage_limit, PARAMETER_STORAGE_WORD},
    [0x05] = {&parameter_current_limit, PARAMETER_STORAGE_WORD},
    [0x06] = {&parameter_soft_start_time, PARAMETER_STORAGE_BYTE},
    [0x07] = {&parameter_soft_stop_time, PARAMETER_STORAGE_BYTE},
    [0x08] = {&parameter_phase_limit, PARAMETER_STORAGE_WORD},
    [0x09] = {&parameter_master_slave_offset, PARAMETER_STORAGE_BYTE},
    [0x0A] = {&parameter_control_method, PARAMETER_STORAGE_BYTE},
    [0x0B] = {&parameter_start_mode, PARAMETER_STORAGE_BYTE},
    [0x0C] = {&parameter_overvoltage_limit, PARAMETER_STORAGE_WORD},
    [0x0D] = {&parameter_overvoltage_time, PARAMETER_STORAGE_BYTE},
    [0x0E] = {&parameter_undervoltage_limit, PARAMETER_STORAGE_WORD},
    [0x0F] = {&parameter_undervoltage_time, PARAMETER_STORAGE_BYTE},
    [0x10] = {&parameter_if_overload_limit, PARAMETER_STORAGE_WORD},
    [0x11] = {&parameter_if_overload_time, PARAMETER_STORAGE_BYTE},
    [0x12] = {&parameter_ct_overload_limit, PARAMETER_STORAGE_WORD},
    [0x13] = {&parameter_ct_overload_time, PARAMETER_STORAGE_BYTE},
    [0x14] = {&parameter_phase_loss_enable, PARAMETER_STORAGE_BYTE},
    [0x15] = {&parameter_phase_balance, PARAMETER_STORAGE_BYTE},
    [0x16] = {&modbus_pid_selection_ptr_val, PARAMETER_STORAGE_BYTE},
    [0x17] = {&parameter_profile4_gain_a, PARAMETER_STORAGE_BYTE},
    [0x18] = {&parameter_profile4_gain_b, PARAMETER_STORAGE_BYTE},
    [0x19] = {&parameter_phase_calib, PARAMETER_STORAGE_BYTE},
    /* 协议保留/运行区：写入统一落到临时工作槽。 */
    [0x1A] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x1B] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x1C] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x1D] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x1E] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x1F] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x20] = {&modbus_runtime_value_a, PARAMETER_STORAGE_WORD},
    [0x21] = {&modbus_runtime_value_b, PARAMETER_STORAGE_WORD},
    [0x22] = {&modbus_runtime_minutes, PARAMETER_STORAGE_WORD},
    [0x23] = {&modbus_runtime_hours, PARAMETER_STORAGE_WORD},
    [0x24] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x25] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x26] = {&modbus_run_flag_ptr_val, PARAMETER_STORAGE_BYTE},
    [0x27] = {&adc_output_reference, PARAMETER_STORAGE_WORD},
    [0x28] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x29] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x2A] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x2B] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x2C] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    [0x2D] = {&modbus_write_scratch, PARAMETER_STORAGE_WORD},
    /* 通信和校准区 0x2E-0x3D */
    [0x2E] = {&communication_slave_address, PARAMETER_STORAGE_BYTE},
    [0x2F] = {&communication_baud_index, PARAMETER_STORAGE_WORD},
    [0x30] = {&communication_frame_mode, PARAMETER_STORAGE_BYTE},
    [0x31] = {&communication_detection, PARAMETER_STORAGE_BYTE},
    [0x32] = {&parameter_current_calibration_a, PARAMETER_STORAGE_WORD},
    [0x33] = {&parameter_current_calibration_b, PARAMETER_STORAGE_WORD},
    [0x34] = {&parameter_current_calibration_c, PARAMETER_STORAGE_WORD},
    [0x35] = {&parameter_field_calibration, PARAMETER_STORAGE_WORD},
    [0x36] = {&parameter_voltage_calibration, PARAMETER_STORAGE_WORD},
    [0x37] = {&parameter_emergency_stop, PARAMETER_STORAGE_BYTE}, /* 寄存器 0x1038：急停设置 */
    [0x38] = {&parameter_auxiliary_mode, PARAMETER_STORAGE_BYTE},
    [0x39] = {&parameter_feedback_mode, PARAMETER_STORAGE_BYTE},
    [0x3A] = {&parameter_input_mode, PARAMETER_STORAGE_BYTE},
    [0x3B] = {&parameter_output_phase, PARAMETER_STORAGE_BYTE},
    [0x3C] = {&parameter_remote_enable, PARAMETER_STORAGE_WORD},
    [0x3D] = {&parameter_start_phase, PARAMETER_STORAGE_WORD}};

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
