/* 参数系统：EEPROM 双银行加载、默认值回写与 live→EEPROM 同步。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "drivers/i2c.h"
#include "app/parameters.h"

/* 上电加载 EEPROM 中的双银行配置；魔数校验失败时写回默认参数并同步活动配置。 */
void parameters_load_config(void) {
  volatile uint8_t *dst_shadow;
  uint8_t read_high;
  uint8_t read_low;

  read_low = 0;
  read_high = 0;
  i2c_read_reg(&read_low, EEPROM_REG_BANK_A_MAGIC_FIRST);
  i2c_read_reg(&read_high, EEPROM_REG_BANK_A_MAGIC_SECOND);
  if (((char)read_low == EEPROM_MAGIC_BANK_A) || ((char)read_high == EEPROM_MAGIC_BANK_A)) {
    i2c_read_reg(&read_low, EEPROM_REG_CONTROL_MODE);
    config_bank_a_control_mode = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_TRANSFORMER_RATIO);
    i2c_read_reg(&read_high, EEPROM_REG_TRANSFORMER_RATIO + 1);
    *(volatile uint32_t *)&config_bank_a_transformer_ratio =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_CURRENT_LIMIT);
    i2c_read_reg(&read_high, EEPROM_REG_CURRENT_LIMIT + 1);
    *(volatile uint32_t *)&config_bank_a_current_limit =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_SOFT_START_TIME);
    config_bank_a_soft_start_time = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_VOLTAGE_LIMIT);
    i2c_read_reg(&read_high, EEPROM_REG_VOLTAGE_LIMIT + 1);
    config_bank_a_voltage_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_SOFT_STOP_TIME);
    config_bank_a_soft_stop_time = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PHASE_LIMIT);
    i2c_read_reg(&read_high, EEPROM_REG_PHASE_LIMIT + 1);
    config_bank_a_phase_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_MASTER_SLAVE_OFFSET);
    config_bank_a_master_slave_offset = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_CURRENT_RANGE);
    i2c_read_reg(&read_high, EEPROM_REG_CURRENT_RANGE + 1);
    config_bank_a_current_range = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_VOLTAGE_RANGE);
    i2c_read_reg(&read_high, EEPROM_REG_VOLTAGE_RANGE + 1);
    config_bank_a_voltage_range = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_CONTROL_METHOD);
    config_bank_a_control_method = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_START_MODE);
    config_bank_a_start_mode = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PHASE_CALIB);
    config_bank_a_phase_calibration = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_EDIT_VALUE);
    i2c_read_reg(&read_high, EEPROM_REG_EDIT_VALUE + 1);
    config_bank_a_edit_value = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_OVERVOLTAGE_LIMIT);
    i2c_read_reg(&read_high, EEPROM_REG_OVERVOLTAGE_LIMIT + 1);
    config_bank_a_overvoltage_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_OVERVOLTAGE_TIME);
    config_bank_a_overvoltage_time = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_UNDERVOLTAGE_LIMIT);
    i2c_read_reg(&read_high, EEPROM_REG_UNDERVOLTAGE_LIMIT + 1);
    config_bank_a_undervoltage_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_UNDERVOLTAGE_TIME);
    config_bank_a_undervoltage_time = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_IF_OVERLOAD_LIMIT);
    i2c_read_reg(&read_high, EEPROM_REG_IF_OVERLOAD_LIMIT + 1);
    config_bank_a_if_overload_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_IF_OVERLOAD_TIME);
    config_bank_a_if_overload_time = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_CT_OVERLOAD_LIMIT);
    i2c_read_reg(&read_high, EEPROM_REG_CT_OVERLOAD_LIMIT + 1);
    config_bank_a_ct_overload_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_CT_OVERLOAD_TIME);
    config_bank_a_ct_overload_time = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PHASE_LOSS_ENABLE);
    config_bank_a_phase_loss_enable = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PHASE_BALANCE);
    config_bank_a_phase_balance = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PID_PROFILE);
    config_bank_a_pid_profile = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE1_GAIN_A);
    config_bank_a_profile1_gain_a = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE1_GAIN_B);
    config_bank_a_profile1_gain_b = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE2_GAIN_A);
    config_bank_a_profile2_gain_a = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE2_GAIN_B);
    config_bank_a_profile2_gain_b = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE3_GAIN_A);
    config_bank_a_profile3_gain_a = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE3_GAIN_B);
    config_bank_a_profile3_gain_b = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE4_GAIN_A);
    config_bank_a_profile4_gain_a = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_PROFILE4_GAIN_B);
    config_bank_a_profile4_gain_b = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_CLOSED_LOOP_THRESHOLD_UPPER);
    config_bank_a_closed_loop_upper = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_CLOSED_LOOP_THRESHOLD_LOWER);
    config_bank_a_closed_loop_lower = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_CLOSED_LOOP_GAIN_HIGH);
    config_bank_a_closed_loop_gain_high = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_CLOSED_LOOP_GAIN_MID);
    config_bank_a_closed_loop_gain_mid = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_CLOSED_LOOP_GAIN_LOW);
    config_bank_a_closed_loop_gain_low = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_COMMUNICATION_SLAVE_ADDRESS);
    config_bank_a_slave_address = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_COMMUNICATION_BAUD_INDEX);
    i2c_read_reg(&read_high, EEPROM_REG_COMMUNICATION_BAUD_INDEX + 1);
    config_bank_a_baud_index = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_COMMUNICATION_FRAME_MODE);
    config_bank_a_frame_mode = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_COMMUNICATION_DETECTION);
    config_bank_a_comm_detection = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_RUNTIME_HOURS);
    i2c_read_reg(&read_high, EEPROM_REG_RUNTIME_HOURS + 1);
    config_bank_a_runtime_hours = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_RUNTIME_MINUTES);
    i2c_read_reg(&read_high, EEPROM_REG_RUNTIME_MINUTES + 1);
    config_bank_a_runtime_minutes = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_RUNTIME_TOTAL);
    i2c_read_reg(&read_high, EEPROM_REG_RUNTIME_TOTAL + 1);
    config_bank_a_runtime_total = (read_high & 0xff) + (read_low & 0xff) * 0x100;
  } else {
    /* —— 银行 A 无魔数：用默认区整组回写 —— */
    i2c_write_reg(config_bank_a_control_mode, EEPROM_REG_CONTROL_MODE);
    i2c_write_reg(config_bank_a_transformer_ratio >> 8, EEPROM_REG_TRANSFORMER_RATIO);
    i2c_write_reg((char)config_bank_a_transformer_ratio, EEPROM_REG_TRANSFORMER_RATIO + 1);
    i2c_write_reg(config_bank_a_current_limit >> 8, EEPROM_REG_CURRENT_LIMIT);
    i2c_write_reg((char)config_bank_a_current_limit, EEPROM_REG_CURRENT_LIMIT + 1);
    i2c_write_reg(default_soft_start_time, EEPROM_REG_SOFT_START_TIME);
    i2c_write_reg(default_voltage_limit >> 8, EEPROM_REG_VOLTAGE_LIMIT);
    i2c_write_reg((char)default_voltage_limit, EEPROM_REG_VOLTAGE_LIMIT + 1);
    i2c_write_reg(default_soft_stop_time, EEPROM_REG_SOFT_STOP_TIME);
    i2c_write_reg(default_phase_limit >> 8, EEPROM_REG_PHASE_LIMIT);
    i2c_write_reg((char)default_phase_limit, EEPROM_REG_PHASE_LIMIT + 1);
    i2c_write_reg(default_master_slave_offset, EEPROM_REG_MASTER_SLAVE_OFFSET);
    i2c_write_reg(default_current_range >> 8, EEPROM_REG_CURRENT_RANGE);
    i2c_write_reg((char)default_current_range, EEPROM_REG_CURRENT_RANGE + 1);
    i2c_write_reg(default_voltage_range >> 8, EEPROM_REG_VOLTAGE_RANGE);
    i2c_write_reg((char)default_voltage_range, EEPROM_REG_VOLTAGE_RANGE + 1);
    i2c_write_reg(default_control_method, EEPROM_REG_CONTROL_METHOD);
    i2c_write_reg(default_start_mode, EEPROM_REG_START_MODE);
    i2c_write_reg(default_phase_calibration, EEPROM_REG_PHASE_CALIB);
    i2c_write_reg(default_edit_value >> 8, EEPROM_REG_EDIT_VALUE);
    i2c_write_reg((char)default_edit_value, EEPROM_REG_EDIT_VALUE + 1);
    i2c_write_reg(default_overvoltage_limit >> 8, EEPROM_REG_OVERVOLTAGE_LIMIT);
    i2c_write_reg((char)default_overvoltage_limit, EEPROM_REG_OVERVOLTAGE_LIMIT + 1);
    i2c_write_reg(default_overvoltage_time, EEPROM_REG_OVERVOLTAGE_TIME);
    i2c_write_reg(default_undervoltage_limit >> 8, EEPROM_REG_UNDERVOLTAGE_LIMIT);
    i2c_write_reg((char)default_undervoltage_limit, EEPROM_REG_UNDERVOLTAGE_LIMIT + 1);
    i2c_write_reg(default_undervoltage_time, EEPROM_REG_UNDERVOLTAGE_TIME);
    i2c_write_reg(default_if_overload_limit >> 8, EEPROM_REG_IF_OVERLOAD_LIMIT);
    i2c_write_reg((char)default_if_overload_limit, EEPROM_REG_IF_OVERLOAD_LIMIT + 1);
    i2c_write_reg(default_if_overload_time, EEPROM_REG_IF_OVERLOAD_TIME);
    i2c_write_reg(default_ct_overload_limit >> 8, EEPROM_REG_CT_OVERLOAD_LIMIT);
    i2c_write_reg((char)default_ct_overload_limit, EEPROM_REG_CT_OVERLOAD_LIMIT + 1);
    i2c_write_reg(default_ct_overload_time, EEPROM_REG_CT_OVERLOAD_TIME);
    i2c_write_reg(default_phase_loss_enable, EEPROM_REG_PHASE_LOSS_ENABLE);
    i2c_write_reg(default_phase_balance, EEPROM_REG_PHASE_BALANCE);
    i2c_write_reg(default_pid_profile, EEPROM_REG_PID_PROFILE);
    i2c_write_reg(default_profile1_gain_a, EEPROM_REG_PROFILE1_GAIN_A);
    i2c_write_reg(default_profile1_gain_b, EEPROM_REG_PROFILE1_GAIN_B);
    i2c_write_reg(default_profile2_gain_a, EEPROM_REG_PROFILE2_GAIN_A);
    i2c_write_reg(default_profile2_gain_b, EEPROM_REG_PROFILE2_GAIN_B);
    i2c_write_reg(default_profile3_gain_a, EEPROM_REG_PROFILE3_GAIN_A);
    i2c_write_reg(default_profile3_gain_b, EEPROM_REG_PROFILE3_GAIN_B);
    i2c_write_reg(default_profile4_gain_a, EEPROM_REG_PROFILE4_GAIN_A);
    i2c_write_reg(default_profile4_gain_b, EEPROM_REG_PROFILE4_GAIN_B);
    i2c_write_reg(default_closed_loop_upper, EEPROM_REG_CLOSED_LOOP_THRESHOLD_UPPER);
    i2c_write_reg(default_closed_loop_lower, EEPROM_REG_CLOSED_LOOP_THRESHOLD_LOWER);
    i2c_write_reg(default_closed_loop_gain_high, EEPROM_REG_CLOSED_LOOP_GAIN_HIGH);
    i2c_write_reg(default_closed_loop_gain_mid, EEPROM_REG_CLOSED_LOOP_GAIN_MID);
    i2c_write_reg(default_closed_loop_gain_low, EEPROM_REG_CLOSED_LOOP_GAIN_LOW);
    i2c_write_reg(default_slave_address, EEPROM_REG_COMMUNICATION_SLAVE_ADDRESS);
    i2c_write_reg(default_baud_index >> 8, EEPROM_REG_COMMUNICATION_BAUD_INDEX);
    i2c_write_reg((char)default_baud_index, EEPROM_REG_COMMUNICATION_BAUD_INDEX + 1);
    i2c_write_reg(default_frame_mode, EEPROM_REG_COMMUNICATION_FRAME_MODE);
    i2c_write_reg(default_comm_detection, EEPROM_REG_COMMUNICATION_DETECTION);
    i2c_write_reg(default_runtime_hours >> 8, EEPROM_REG_RUNTIME_HOURS);
    i2c_write_reg((char)default_runtime_hours, EEPROM_REG_RUNTIME_HOURS + 1);
    i2c_write_reg(default_runtime_minutes >> 8, EEPROM_REG_RUNTIME_MINUTES);
    i2c_write_reg((char)default_runtime_minutes, EEPROM_REG_RUNTIME_MINUTES + 1);
    i2c_write_reg(default_runtime_total >> 8, EEPROM_REG_RUNTIME_TOTAL);
    i2c_write_reg((char)default_runtime_total, EEPROM_REG_RUNTIME_TOTAL + 1);
    i2c_write_reg(EEPROM_MAGIC_BANK_A, EEPROM_REG_BANK_A_MAGIC_FIRST);
    i2c_write_reg(EEPROM_MAGIC_BANK_A, EEPROM_REG_BANK_A_MAGIC_SECOND);
  }
  i2c_read_reg(&read_low, EEPROM_REG_BANK_B_MAGIC_FIRST);
  i2c_read_reg(&read_high, EEPROM_REG_BANK_B_MAGIC_SECOND);
  if (((char)read_low == EEPROM_MAGIC_BANK_B) || ((char)read_high == EEPROM_MAGIC_BANK_B)) {
    i2c_read_reg(&read_low, EEPROM_REG_EMERGENCY_STOP);
    config_bank_b_emergency_stop = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_FEEDBACK_MODE);
    config_bank_b_feedback_mode = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_INPUT_MODE);
    config_bank_b_input_mode = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_AUXILIARY_MODE);
    config_bank_b_auxiliary_mode = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_OUTPUT_PHASE);
    config_bank_b_output_phase = (char)read_low;
    i2c_read_reg(&read_low, EEPROM_REG_REMOTE_ENABLE);
    i2c_read_reg(&read_high, EEPROM_REG_REMOTE_ENABLE + 1);
    *(volatile uint32_t *)&config_bank_b_remote_enable =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_START_PHASE);
    i2c_read_reg(&read_high, EEPROM_REG_START_PHASE + 1);
    *(volatile uint32_t *)&config_bank_b_start_phase =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_FREQUENCY_ADJUST);
    i2c_read_reg(&read_high, EEPROM_REG_FREQUENCY_ADJUST + 1);
    *(volatile uint32_t *)&config_bank_b_frequency_adjust =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_CURRENT_CALIBRATION_A);
    i2c_read_reg(&read_high, EEPROM_REG_CURRENT_CALIBRATION_A + 1);
    *(volatile uint32_t *)&config_bank_b_current_calibration_a =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_CURRENT_CALIBRATION_B);
    i2c_read_reg(&read_high, EEPROM_REG_CURRENT_CALIBRATION_B + 1);
    *(volatile uint32_t *)&config_bank_b_current_calibration_b =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_CURRENT_CALIBRATION_C);
    i2c_read_reg(&read_high, EEPROM_REG_CURRENT_CALIBRATION_C + 1);
    *(volatile uint32_t *)&config_bank_b_current_calibration_c =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_FIELD_CALIBRATION);
    i2c_read_reg(&read_high, EEPROM_REG_FIELD_CALIBRATION + 1);
    *(volatile uint32_t *)&config_bank_b_field_calibration =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_VOLTAGE_CALIBRATION);
    i2c_read_reg(&read_high, EEPROM_REG_VOLTAGE_CALIBRATION + 1);
    *(volatile uint32_t *)&config_bank_b_voltage_calibration =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_ACCESS_STATUS);
    i2c_read_reg(&read_high, EEPROM_REG_ACCESS_STATUS + 1);
    config_bank_b_access_status = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_AUTH_STATUS);
    i2c_read_reg(&read_high, EEPROM_REG_AUTH_STATUS + 1);
    *(volatile uint32_t *)&config_bank_b_auth_status =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, EEPROM_REG_STATE_CODE);
    i2c_read_reg(&read_high, EEPROM_REG_STATE_CODE + 1);
    *(volatile uint32_t *)&config_bank_b_state_code =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
  } else {
    /* —— 银行 B 无魔数：用默认区整组回写 —— */
    i2c_write_reg(config_bank_b_emergency_stop, EEPROM_REG_EMERGENCY_STOP);
    i2c_write_reg(config_bank_b_feedback_mode, EEPROM_REG_FEEDBACK_MODE);
    i2c_write_reg(config_bank_b_input_mode, EEPROM_REG_INPUT_MODE);
    i2c_write_reg(config_bank_b_auxiliary_mode, EEPROM_REG_AUXILIARY_MODE);
    i2c_write_reg(config_bank_b_output_phase, EEPROM_REG_OUTPUT_PHASE);
    i2c_write_reg(config_bank_b_remote_enable >> 8, EEPROM_REG_REMOTE_ENABLE);
    i2c_write_reg((char)config_bank_b_remote_enable, EEPROM_REG_REMOTE_ENABLE + 1);
    i2c_write_reg(config_bank_b_start_phase >> 8, EEPROM_REG_START_PHASE);
    i2c_write_reg((char)config_bank_b_start_phase, EEPROM_REG_START_PHASE + 1);
    i2c_write_reg(config_bank_b_frequency_adjust >> 8, EEPROM_REG_FREQUENCY_ADJUST);
    i2c_write_reg((char)config_bank_b_frequency_adjust, EEPROM_REG_FREQUENCY_ADJUST + 1);
    i2c_write_reg(config_bank_b_current_calibration_a >> 8, EEPROM_REG_CURRENT_CALIBRATION_A);
    i2c_write_reg((char)config_bank_b_current_calibration_a, EEPROM_REG_CURRENT_CALIBRATION_A + 1);
    i2c_write_reg(config_bank_b_current_calibration_b >> 8, EEPROM_REG_CURRENT_CALIBRATION_B);
    i2c_write_reg((char)config_bank_b_current_calibration_b, EEPROM_REG_CURRENT_CALIBRATION_B + 1);
    i2c_write_reg(config_bank_b_current_calibration_c >> 8, EEPROM_REG_CURRENT_CALIBRATION_C);
    i2c_write_reg((char)config_bank_b_current_calibration_c, EEPROM_REG_CURRENT_CALIBRATION_C + 1);
    i2c_write_reg(config_bank_b_field_calibration >> 8, EEPROM_REG_FIELD_CALIBRATION);
    i2c_write_reg((char)config_bank_b_field_calibration, EEPROM_REG_FIELD_CALIBRATION + 1);
    i2c_write_reg(config_bank_b_voltage_calibration >> 8, EEPROM_REG_VOLTAGE_CALIBRATION);
    i2c_write_reg((char)config_bank_b_voltage_calibration, EEPROM_REG_VOLTAGE_CALIBRATION + 1);
    i2c_write_reg(config_bank_b_auth_status >> 8, EEPROM_REG_AUTH_STATUS);
    i2c_write_reg((char)config_bank_b_auth_status, EEPROM_REG_AUTH_STATUS + 1);
    i2c_write_reg(config_bank_b_state_code >> 8, EEPROM_REG_STATE_CODE);
    i2c_write_reg((char)config_bank_b_state_code, EEPROM_REG_STATE_CODE + 1);
    i2c_write_reg(EEPROM_MAGIC_BANK_B, EEPROM_REG_BANK_B_MAGIC_FIRST);
    i2c_write_reg(EEPROM_MAGIC_BANK_B, EEPROM_REG_BANK_B_MAGIC_SECOND);
  }
  /* —— shadow→live 拷贝（银行 B 默认区 → 活动参数区）—— */
  parameter_control_mode = config_bank_a_control_mode;
  parameter_transformer_ratio = config_bank_a_transformer_ratio;
  parameter_current_limit = config_bank_a_current_limit;
  parameter_soft_start_time = config_bank_a_soft_start_time;
  parameter_voltage_limit = config_bank_a_voltage_limit;
  parameter_soft_stop_time = config_bank_a_soft_stop_time;
  parameter_phase_limit = config_bank_a_phase_limit;
  parameter_master_slave_offset = config_bank_a_master_slave_offset;
  parameter_current_range = config_bank_a_current_range;
  parameter_voltage_range = config_bank_a_voltage_range;
  parameter_control_method = config_bank_a_control_method;
  parameter_start_mode = config_bank_a_start_mode;
  parameter_phase_calib = config_bank_a_phase_calibration;
  parameter_edit_value = config_bank_a_edit_value;
  parameter_emergency_stop = config_bank_b_emergency_stop; /* 保护参数首字节 */
  parameter_auxiliary_mode = config_bank_b_auxiliary_mode;
  parameter_output_phase = config_bank_b_output_phase;
  parameter_feedback_mode = config_bank_b_feedback_mode;
  parameter_input_mode = config_bank_b_input_mode;
  parameter_current_calibration_a = *(volatile uint32_t *)&config_bank_b_current_calibration_a;
  parameter_current_calibration_b = *(volatile uint32_t *)&config_bank_b_current_calibration_b;
  parameter_current_calibration_c = *(volatile uint32_t *)&config_bank_b_current_calibration_c;
  parameter_field_calibration = *(volatile uint32_t *)&config_bank_b_field_calibration;
  parameter_voltage_calibration = *(volatile uint32_t *)&config_bank_b_voltage_calibration;
  parameter_remote_enable = *(volatile uint32_t *)&config_bank_b_remote_enable;
  parameter_start_phase = *(volatile uint32_t *)&config_bank_b_start_phase;
  parameter_overvoltage_limit = config_bank_a_overvoltage_limit;
  parameter_overvoltage_time = config_bank_a_overvoltage_time; /* PID / 通讯区 */
  parameter_undervoltage_limit = config_bank_a_undervoltage_limit;
  parameter_undervoltage_time = config_bank_a_undervoltage_time;
  parameter_if_overload_limit = config_bank_a_if_overload_limit;
  parameter_if_overload_time = config_bank_a_if_overload_time;
  parameter_ct_overload_limit = config_bank_a_ct_overload_limit;
  parameter_ct_overload_time = config_bank_a_ct_overload_time;
  parameter_phase_loss_enable = config_bank_a_phase_loss_enable;
  parameter_phase_balance = config_bank_a_phase_balance;
  parameter_pid_profile = config_bank_a_pid_profile;
  parameter_profile1_gain_a = config_bank_a_profile1_gain_a;
  parameter_profile1_gain_b = config_bank_a_profile1_gain_b;
  parameter_profile2_gain_a = config_bank_a_profile2_gain_a;
  parameter_profile2_gain_b = config_bank_a_profile2_gain_b;
  parameter_profile3_gain_a = config_bank_a_profile3_gain_a;
  parameter_profile3_gain_b = config_bank_a_profile3_gain_b;
  parameter_profile4_gain_a = config_bank_a_profile4_gain_a;
  parameter_profile4_gain_b = config_bank_a_profile4_gain_b;
  dst_shadow = &closed_loop_threshold_upper;
  closed_loop_threshold_upper = eeprom_shadow_closed_loop_upper;
  *dst_shadow = eeprom_shadow_closed_loop_upper;
  closed_loop_gain_high = eeprom_shadow_closed_loop_gain_high;
  closed_loop_gain_mid = eeprom_shadow_closed_loop_gain_mid;
  closed_loop_gain_low = eeprom_shadow_closed_loop_gain_low;
  communication_slave_address = eeprom_shadow_slave_address;
  communication_baud_index = eeprom_shadow_baud_index;
  communication_frame_mode = eeprom_shadow_frame_mode;
  communication_detection = eeprom_shadow_comm_detection;
  parameter_runtime_hours = eeprom_shadow_runtime_hours;
  parameter_runtime_minutes = eeprom_shadow_runtime_minutes;
  parameter_runtime_total = eeprom_shadow_runtime_total;
  parameter_frequency_adjust = eeprom_shadow_frequency_adjust;
  parameter_access_status = eeprom_shadow_access_status;
  parameter_auth_status = eeprom_shadow_auth_status;
  parameter_state_code = eeprom_shadow_state_code;

  if (parameter_pid_profile == '\x01') {
    parameter_active_gain_a = parameter_profile1_gain_a;
    parameter_active_gain_b = parameter_profile1_gain_b;
  }
  if (parameter_pid_profile == '\x02') {
    parameter_active_gain_a = parameter_profile2_gain_a;
    parameter_active_gain_b = parameter_profile2_gain_b;
  }
  if (parameter_pid_profile == '\x03') {
    parameter_active_gain_a = parameter_profile3_gain_a;
    parameter_active_gain_b = parameter_profile3_gain_b;
  }
  if (parameter_pid_profile == '\x04') {
    parameter_active_gain_a = parameter_profile4_gain_a;
    parameter_active_gain_b = parameter_profile4_gain_b;
  }
  return;
}

static const eeprom_parameter_desc_t eeprom_parameter_table[] = {
    /* 基本参数 */
    {&parameter_control_mode, &eeprom_shadow_control_mode, EEPROM_REG_CONTROL_MODE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_transformer_ratio, &eeprom_shadow_transformer_ratio, EEPROM_REG_TRANSFORMER_RATIO,
     PARAMETER_STORAGE_WORD},
    {&parameter_current_limit, &eeprom_shadow_current_limit, EEPROM_REG_CURRENT_LIMIT,
     PARAMETER_STORAGE_WORD},
    {&parameter_soft_start_time, &eeprom_shadow_soft_start_time, EEPROM_REG_SOFT_START_TIME,
     PARAMETER_STORAGE_BYTE},
    {&parameter_voltage_limit, &eeprom_shadow_voltage_limit, EEPROM_REG_VOLTAGE_LIMIT,
     PARAMETER_STORAGE_WORD},
    {&parameter_soft_stop_time, &eeprom_shadow_soft_stop_time, EEPROM_REG_SOFT_STOP_TIME,
     PARAMETER_STORAGE_BYTE},
    {&parameter_phase_limit, &eeprom_shadow_phase_limit, EEPROM_REG_PHASE_LIMIT,
     PARAMETER_STORAGE_WORD},
    {&parameter_master_slave_offset, &eeprom_shadow_master_slave_offset,
     EEPROM_REG_MASTER_SLAVE_OFFSET, PARAMETER_STORAGE_BYTE},
    {&parameter_current_range, &eeprom_shadow_current_range, EEPROM_REG_CURRENT_RANGE,
     PARAMETER_STORAGE_WORD},
    {&parameter_voltage_range, &eeprom_shadow_voltage_range, EEPROM_REG_VOLTAGE_RANGE,
     PARAMETER_STORAGE_WORD},
    {&parameter_control_method, &eeprom_shadow_control_method, EEPROM_REG_CONTROL_METHOD,
     PARAMETER_STORAGE_BYTE},
    {&parameter_start_mode, &eeprom_shadow_start_mode, EEPROM_REG_START_MODE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_phase_calib, &eeprom_shadow_phase_calib, EEPROM_REG_PHASE_CALIB,
     PARAMETER_STORAGE_BYTE},
    {&parameter_edit_value, &eeprom_shadow_edit_value, EEPROM_REG_EDIT_VALUE,
     PARAMETER_STORAGE_WORD},
    /* 保护参数 */
    {&parameter_emergency_stop, &eeprom_shadow_emergency_stop, EEPROM_REG_EMERGENCY_STOP,
     PARAMETER_STORAGE_BYTE},
    {&parameter_feedback_mode, &eeprom_shadow_feedback_mode, EEPROM_REG_FEEDBACK_MODE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_input_mode, &eeprom_shadow_input_mode, EEPROM_REG_INPUT_MODE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_auxiliary_mode, &eeprom_shadow_auxiliary_mode, EEPROM_REG_AUXILIARY_MODE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_output_phase, &eeprom_shadow_output_phase, EEPROM_REG_OUTPUT_PHASE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_remote_enable, &eeprom_shadow_remote_enable, EEPROM_REG_REMOTE_ENABLE,
     PARAMETER_STORAGE_WORD},
    {&parameter_start_phase, &eeprom_shadow_start_phase, EEPROM_REG_START_PHASE,
     PARAMETER_STORAGE_WORD},
    {&parameter_overvoltage_limit, &eeprom_shadow_overvoltage_limit, EEPROM_REG_OVERVOLTAGE_LIMIT,
     PARAMETER_STORAGE_WORD},
    {&parameter_overvoltage_time, &eeprom_shadow_overvoltage_time, EEPROM_REG_OVERVOLTAGE_TIME,
     PARAMETER_STORAGE_BYTE},
    {&parameter_undervoltage_limit, &eeprom_shadow_undervoltage_limit,
     EEPROM_REG_UNDERVOLTAGE_LIMIT, PARAMETER_STORAGE_WORD},
    {&parameter_undervoltage_time, &eeprom_shadow_undervoltage_time, EEPROM_REG_UNDERVOLTAGE_TIME,
     PARAMETER_STORAGE_BYTE},
    {&parameter_if_overload_limit, &eeprom_shadow_if_overload_limit, EEPROM_REG_IF_OVERLOAD_LIMIT,
     PARAMETER_STORAGE_WORD},
    {&parameter_if_overload_time, &eeprom_shadow_if_overload_time, EEPROM_REG_IF_OVERLOAD_TIME,
     PARAMETER_STORAGE_BYTE},
    {&parameter_ct_overload_limit, &eeprom_shadow_ct_overload_limit, EEPROM_REG_CT_OVERLOAD_LIMIT,
     PARAMETER_STORAGE_WORD},
    {&parameter_ct_overload_time, &eeprom_shadow_ct_overload_time, EEPROM_REG_CT_OVERLOAD_TIME,
     PARAMETER_STORAGE_BYTE},
    {&parameter_phase_loss_enable, &eeprom_shadow_phase_loss_enable, EEPROM_REG_PHASE_LOSS_ENABLE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_phase_balance, &eeprom_shadow_phase_balance, EEPROM_REG_PHASE_BALANCE,
     PARAMETER_STORAGE_BYTE},
    /* PID、闭环和通信参数 */
    {&parameter_pid_profile, &eeprom_shadow_pid_profile, EEPROM_REG_PID_PROFILE,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile1_gain_a, &eeprom_shadow_profile1_gain_a, EEPROM_REG_PROFILE1_GAIN_A,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile1_gain_b, &eeprom_shadow_profile1_gain_b, EEPROM_REG_PROFILE1_GAIN_B,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile2_gain_a, &eeprom_shadow_profile2_gain_a, EEPROM_REG_PROFILE2_GAIN_A,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile2_gain_b, &eeprom_shadow_profile2_gain_b, EEPROM_REG_PROFILE2_GAIN_B,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile3_gain_a, &eeprom_shadow_profile3_gain_a, EEPROM_REG_PROFILE3_GAIN_A,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile3_gain_b, &eeprom_shadow_profile3_gain_b, EEPROM_REG_PROFILE3_GAIN_B,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile4_gain_a, &eeprom_shadow_profile4_gain_a, EEPROM_REG_PROFILE4_GAIN_A,
     PARAMETER_STORAGE_BYTE},
    {&parameter_profile4_gain_b, &eeprom_shadow_profile4_gain_b, EEPROM_REG_PROFILE4_GAIN_B,
     PARAMETER_STORAGE_BYTE},
    {&closed_loop_threshold_upper, &eeprom_shadow_closed_loop_upper,
     EEPROM_REG_CLOSED_LOOP_THRESHOLD_UPPER, PARAMETER_STORAGE_BYTE},
    {&closed_loop_threshold_lower, &eeprom_shadow_closed_loop_lower,
     EEPROM_REG_CLOSED_LOOP_THRESHOLD_LOWER, PARAMETER_STORAGE_BYTE},
    {&closed_loop_gain_high, &eeprom_shadow_closed_loop_gain_high, EEPROM_REG_CLOSED_LOOP_GAIN_HIGH,
     PARAMETER_STORAGE_BYTE},
    {&closed_loop_gain_mid, &eeprom_shadow_closed_loop_gain_mid, EEPROM_REG_CLOSED_LOOP_GAIN_MID,
     PARAMETER_STORAGE_BYTE},
    {&closed_loop_gain_low, &eeprom_shadow_closed_loop_gain_low, EEPROM_REG_CLOSED_LOOP_GAIN_LOW,
     PARAMETER_STORAGE_BYTE},
    {&communication_slave_address, &eeprom_shadow_slave_address,
     EEPROM_REG_COMMUNICATION_SLAVE_ADDRESS, PARAMETER_STORAGE_BYTE},
    {&communication_baud_index, &eeprom_shadow_baud_index, EEPROM_REG_COMMUNICATION_BAUD_INDEX,
     PARAMETER_STORAGE_WORD},
    {&communication_frame_mode, &eeprom_shadow_frame_mode, EEPROM_REG_COMMUNICATION_FRAME_MODE,
     PARAMETER_STORAGE_BYTE},
    {&communication_detection, &eeprom_shadow_comm_detection, EEPROM_REG_COMMUNICATION_DETECTION,
     PARAMETER_STORAGE_BYTE},
    /* 运行时和校准参数 */
    {&parameter_runtime_hours, &eeprom_shadow_runtime_hours, EEPROM_REG_RUNTIME_HOURS,
     PARAMETER_STORAGE_WORD},
    {&parameter_runtime_minutes, &eeprom_shadow_runtime_minutes, EEPROM_REG_RUNTIME_MINUTES,
     PARAMETER_STORAGE_WORD},
    {&parameter_runtime_total, &eeprom_shadow_runtime_total, EEPROM_REG_RUNTIME_TOTAL,
     PARAMETER_STORAGE_WORD},
    {&parameter_frequency_adjust, &eeprom_shadow_frequency_adjust, EEPROM_REG_FREQUENCY_ADJUST,
     PARAMETER_STORAGE_WORD},
    {&parameter_current_calibration_a, &eeprom_shadow_current_calibration_a,
     EEPROM_REG_CURRENT_CALIBRATION_A, PARAMETER_STORAGE_WORD},
    {&parameter_current_calibration_b, &eeprom_shadow_current_calibration_b,
     EEPROM_REG_CURRENT_CALIBRATION_B, PARAMETER_STORAGE_WORD},
    {&parameter_current_calibration_c, &eeprom_shadow_current_calibration_c,
     EEPROM_REG_CURRENT_CALIBRATION_C, PARAMETER_STORAGE_WORD},
    {&parameter_field_calibration, &eeprom_shadow_field_calibration, EEPROM_REG_FIELD_CALIBRATION,
     PARAMETER_STORAGE_WORD},
    {&parameter_voltage_calibration, &eeprom_shadow_voltage_calibration,
     EEPROM_REG_VOLTAGE_CALIBRATION, PARAMETER_STORAGE_WORD},
    {&parameter_access_status, &eeprom_shadow_access_status, EEPROM_REG_ACCESS_STATUS,
     PARAMETER_STORAGE_WORD},
    {&parameter_auth_status, &eeprom_shadow_auth_status, EEPROM_REG_AUTH_STATUS,
     PARAMETER_STORAGE_WORD},
    {&parameter_state_code, &eeprom_shadow_state_code, EEPROM_REG_STATE_CODE,
     PARAMETER_STORAGE_WORD}};

/* 按参数存储宽度从指定地址读取当前值。 */
static uint32_t eeprom_parameter_read(volatile void *address,
                                      parameter_storage_width_t storage_width) {
  if (storage_width == PARAMETER_STORAGE_BYTE) {
    return *(volatile uint8_t *)address;
  }
  return *(volatile uint32_t *)address;
}

/* 按参数存储宽度向指定地址写入值。 */
static void eeprom_parameter_write(volatile void *address, parameter_storage_width_t storage_width,
                                   uint32_t value) {
  if (storage_width == PARAMETER_STORAGE_BYTE) {
    *(volatile uint8_t *)address = (uint8_t)value;
  } else {
    *(volatile uint32_t *)address = value;
  }
}

/* 比较参数当前值与 EEPROM 镜像，不同则更新镜像并按字节写回 EEPROM。 */
static void eeprom_sync_parameter(const eeprom_parameter_desc_t *descriptor) {
  uint32_t live_value = eeprom_parameter_read(descriptor->live_address, descriptor->storage_width);
  uint32_t shadow_value =
      eeprom_parameter_read(descriptor->shadow_address, descriptor->storage_width);

  if (live_value == shadow_value) {
    return;
  }

  eeprom_parameter_write(descriptor->shadow_address, descriptor->storage_width, live_value);
  if (descriptor->storage_width == PARAMETER_STORAGE_WORD) {
    i2c_write_reg(live_value >> 8, descriptor->eeprom_register);
    i2c_write_reg(live_value & 0xFF, descriptor->eeprom_register + 1);
  } else {
    i2c_write_reg(live_value, descriptor->eeprom_register);
  }
}

/* 遍历参数描述表，把所有变化的活动参数同步到 EEPROM。 */
void parameters_sync_to_eeprom(void) {
  uint32_t descriptor_index;
  uint32_t descriptor_count = sizeof(eeprom_parameter_table) / sizeof(eeprom_parameter_table[0]);

  for (descriptor_index = 0; descriptor_index < descriptor_count; descriptor_index++) {
    eeprom_sync_parameter(&eeprom_parameter_table[descriptor_index]);
  }
}
