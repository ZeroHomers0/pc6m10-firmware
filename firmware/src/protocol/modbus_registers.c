/* Modbus 保持寄存器描述表与读写实现。 */

#include <stdint.h>
#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "protocol/modbus.h"

/* Modbus 读保持寄存器（reg_addr=寄存器号 & 0xFFF）
 * 状态槽=寄存器号、状态槽=控制方式组选择(1..4)，
 * 组基址：组1→状态槽/状态槽、组2→状态槽/状态槽、
 * 组3→状态槽/状态槽、组4→状态槽/状态槽；
 * reg 0x00-0x3E 用 tbb 跳表（原 0x00B09A 起 63 项字节表）分派到 63 个代码块，
 * 每块写自己的目标地址（0x1A-0x1F/0x24-0x25 等保留项恒写 0） */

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
    [0x37] = {&parameter_emergency_stop, PARAMETER_STORAGE_BYTE},
    [0x38] = {&parameter_auxiliary_mode, PARAMETER_STORAGE_BYTE},
    [0x39] = {&parameter_feedback_mode, PARAMETER_STORAGE_BYTE},
    [0x3A] = {&parameter_input_mode, PARAMETER_STORAGE_BYTE},
    [0x3B] = {&parameter_output_phase, PARAMETER_STORAGE_BYTE},
    [0x3C] = {&parameter_remote_enable, PARAMETER_STORAGE_WORD},
    [0x3D] = {&parameter_start_phase, PARAMETER_STORAGE_WORD},
    [0x3E] = {&output_divisor, PARAMETER_STORAGE_WORD}};

static uint32_t modbus_read_descriptor_value(const modbus_register_desc_t *descriptor) {
  if (descriptor->storage_width == PARAMETER_STORAGE_BYTE) {
    return *(volatile uint8_t *)descriptor->address;
  }
  return *(volatile uint32_t *)descriptor->address;
}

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
    /*原固件 `ldrb r4,[状态槽]`：原机按低 8 位查表，此处同样截断后再索引 */
    const modbus_register_desc_t *descriptor = &modbus_read_register_table[(uint8_t)register_index];
    if (descriptor->address == 0) {
      *out_val = 0;
    } else {
      *out_val = modbus_read_descriptor_value(descriptor);
    }
  }
  return 0;
}

/* Modbus 写保持寄存器（src_val=数据指针、reg_addr=寄存器号）
 * 状态槽=寄存器号；0x1A-0x1F/0x24-0x25/0x28-0x2D 映射到 状态槽（保留/汇总区），
 * 0x2E-0x3D 十六项用 trampoline（0xB984..0xB9C4）各写自己的目标地址 */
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
    /* 协议保留/运行区：保留写入目标以匹配原固件行为 */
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
    [0x37] = {&parameter_emergency_stop, PARAMETER_STORAGE_BYTE},
    [0x38] = {&parameter_auxiliary_mode, PARAMETER_STORAGE_BYTE},
    [0x39] = {&parameter_feedback_mode, PARAMETER_STORAGE_BYTE},
    [0x3A] = {&parameter_input_mode, PARAMETER_STORAGE_BYTE},
    [0x3B] = {&parameter_output_phase, PARAMETER_STORAGE_BYTE},
    [0x3C] = {&parameter_remote_enable, PARAMETER_STORAGE_WORD},
    [0x3D] = {&parameter_start_phase, PARAMETER_STORAGE_WORD}};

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
    /*原固件 `ldrb r4,[状态槽]`：原机按低 8 位查表，此处同样截断后再索引 */
    const modbus_register_desc_t *descriptor =
        &modbus_write_register_table[(uint8_t)register_index];
    modbus_write_descriptor(descriptor, src_val);
  }
  return 0;
}
