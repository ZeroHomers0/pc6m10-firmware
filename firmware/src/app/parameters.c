/* 参数系统：EEPROM 双银行加载、默认值回写与 live→EEPROM 同步。 */

#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "drivers/i2c.h"
#include "app/parameters.h"

/* 上电装载配置（main 启动序列第 11 步 parameters_load_config）
 * · 银行 A：reg5/6 任一 == 'U' 则整组从 EEPROM 读入 live；
 * 否则以 状态槽.. 默认值整组回写并置魔数 0x55
 * · 银行 B：reg7/8 任一 == 'f' 则整组读入；否则回写默认 + 置魔数 0x66
 * · shadow→live 拷贝 + 增益对选择
 * 局部（i2c_read_reg 逐字节读回）：
 * read_low / read_high —— 读回字节临时值；16 位参数各占一个 EEPROM 字节，
 * 拼合成 *(uint32_t*)parameter_address = (read_high<<8)|read_low；单字节参数仅用 read_low
 * dst_shadow —— 银行 B shadow→live 拷贝目的指针（状态槽） */

void parameters_load_config(void) {
  volatile uint8_t *dst_shadow;
  uint8_t read_high;
  uint8_t read_low;

  read_low = 0;
  read_high = 0;
  i2c_read_reg(&read_low, 5);
  i2c_read_reg(&read_high, 6);
  if (((char)read_low == 'U') || ((char)read_high == 'U')) {
    i2c_read_reg(&read_low, 10);
    config_bank_a_control_mode = (char)read_low;
    i2c_read_reg(&read_low, 0xb);
    i2c_read_reg(&read_high, 0xc);
    *(volatile uint32_t *)&config_bank_a_transformer_ratio =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xd);
    i2c_read_reg(&read_high, 0xe);
    *(volatile uint32_t *)&config_bank_a_current_limit =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xf);
    config_bank_a_soft_start_time = (char)read_low;
    i2c_read_reg(&read_low, 0x10);
    i2c_read_reg(&read_high, 0x11);
    config_bank_a_voltage_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x12);
    config_bank_a_soft_stop_time = (char)read_low;
    i2c_read_reg(&read_low, 0x13);
    i2c_read_reg(&read_high, 0x14);
    config_bank_a_phase_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x15);
    config_bank_a_master_slave_offset = (char)read_low;
    i2c_read_reg(&read_low, 0x16);
    i2c_read_reg(&read_high, 0x17);
    config_bank_a_current_range = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x18);
    i2c_read_reg(&read_high, 0x19);
    config_bank_a_voltage_range = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x1a);
    config_bank_a_control_method = (char)read_low;
    i2c_read_reg(&read_low, 0x1b);
    config_bank_a_start_mode = (char)read_low;
    i2c_read_reg(&read_low, 0x1c);
    config_bank_a_phase_calibration = (char)read_low;
    i2c_read_reg(&read_low, 0x1d);
    i2c_read_reg(&read_high, 0x1e);
    config_bank_a_edit_value = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x32);
    i2c_read_reg(&read_high, 0x33);
    config_bank_a_overvoltage_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x34);
    config_bank_a_overvoltage_time = (char)read_low;
    i2c_read_reg(&read_low, 0x35);
    i2c_read_reg(&read_high, 0x36);
    config_bank_a_undervoltage_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x37);
    config_bank_a_undervoltage_time = (char)read_low;
    i2c_read_reg(&read_low, 0x38);
    i2c_read_reg(&read_high, 0x39);
    config_bank_a_if_overload_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x3a);
    config_bank_a_if_overload_time = (char)read_low;
    i2c_read_reg(&read_low, 0x3b);
    i2c_read_reg(&read_high, 0x3c);
    config_bank_a_ct_overload_limit = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x3d);
    config_bank_a_ct_overload_time = (char)read_low;
    i2c_read_reg(&read_low, 0x3e);
    config_bank_a_phase_loss_enable = (char)read_low;
    i2c_read_reg(&read_low, 0x3f);
    config_bank_a_phase_balance = (char)read_low;
    i2c_read_reg(&read_low, 0x5a);
    config_bank_a_pid_profile = (char)read_low;
    i2c_read_reg(&read_low, 0x5b);
    config_bank_a_profile1_gain_a = (char)read_low;
    i2c_read_reg(&read_low, 0x5c);
    config_bank_a_profile1_gain_b = (char)read_low;
    i2c_read_reg(&read_low, 0x5d);
    config_bank_a_profile2_gain_a = (char)read_low;
    i2c_read_reg(&read_low, 0x5e);
    config_bank_a_profile2_gain_b = (char)read_low;
    i2c_read_reg(&read_low, 0x5f);
    config_bank_a_profile3_gain_a = (char)read_low;
    i2c_read_reg(&read_low, 0x60);
    config_bank_a_profile3_gain_b = (char)read_low;
    i2c_read_reg(&read_low, 0x61);
    config_bank_a_profile4_gain_a = (char)read_low;
    i2c_read_reg(&read_low, 0x62);
    config_bank_a_profile4_gain_b = (char)read_low;
    i2c_read_reg(&read_low, 0x6e);
    config_bank_a_closed_loop_upper = (char)read_low;
    i2c_read_reg(&read_low, 0x6f);
    config_bank_a_closed_loop_lower = (char)read_low;
    i2c_read_reg(&read_low, 0x70);
    config_bank_a_closed_loop_gain_high = (char)read_low;
    i2c_read_reg(&read_low, 0x71);
    config_bank_a_closed_loop_gain_mid = (char)read_low;
    i2c_read_reg(&read_low, 0x72);
    config_bank_a_closed_loop_gain_low = (char)read_low;
    i2c_read_reg(&read_low, 100);
    config_bank_a_slave_address = (char)read_low;
    i2c_read_reg(&read_low, 0x65);
    i2c_read_reg(&read_high, 0x66);
    config_bank_a_baud_index = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x67);
    config_bank_a_frame_mode = (char)read_low;
    i2c_read_reg(&read_low, 0x68);
    config_bank_a_comm_detection = (char)read_low;
    i2c_read_reg(&read_low, 0x97);
    i2c_read_reg(&read_high, 0x98);
    config_bank_a_runtime_hours = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x99);
    i2c_read_reg(&read_high, 0x9a);
    config_bank_a_runtime_minutes = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x9b);
    i2c_read_reg(&read_high, 0x9c);
    config_bank_a_runtime_total = (read_high & 0xff) + (read_low & 0xff) * 0x100;
  } else {
    /* —— 银行 A 无魔数：用默认区整组回写 —— */
    i2c_write_reg(config_bank_a_control_mode, 10);
    i2c_write_reg(config_bank_a_transformer_ratio >> 8, 0xb);
    i2c_write_reg((char)config_bank_a_transformer_ratio, 0xc);
    i2c_write_reg(config_bank_a_current_limit >> 8, 0xd);
    i2c_write_reg((char)config_bank_a_current_limit, 0xe);
    i2c_write_reg(default_soft_start_time, 0xf);
    i2c_write_reg(default_voltage_limit >> 8, 0x10);
    i2c_write_reg((char)default_voltage_limit, 0x11);
    i2c_write_reg(default_soft_stop_time, 0x12);
    i2c_write_reg(default_phase_limit >> 8, 0x13);
    i2c_write_reg((char)default_phase_limit, 0x14);
    i2c_write_reg(default_master_slave_offset, 0x15);
    i2c_write_reg(default_current_range >> 8, 0x16);
    i2c_write_reg((char)default_current_range, 0x17);
    i2c_write_reg(default_voltage_range >> 8, 0x18);
    i2c_write_reg((char)default_voltage_range, 0x19);
    i2c_write_reg(default_control_method, 0x1a);
    i2c_write_reg(default_start_mode, 0x1b);
    i2c_write_reg(default_phase_calibration, 0x1c);
    i2c_write_reg(default_edit_value >> 8, 0x1d);
    i2c_write_reg((char)default_edit_value, 0x1e);
    i2c_write_reg(default_overvoltage_limit >> 8, 0x32);
    i2c_write_reg((char)default_overvoltage_limit, 0x33);
    i2c_write_reg(default_overvoltage_time, 0x34);
    i2c_write_reg(default_undervoltage_limit >> 8, 0x35);
    i2c_write_reg((char)default_undervoltage_limit, 0x36);
    i2c_write_reg(default_undervoltage_time, 0x37);
    i2c_write_reg(default_if_overload_limit >> 8, 0x38);
    i2c_write_reg((char)default_if_overload_limit, 0x39);
    i2c_write_reg(default_if_overload_time, 0x3a);
    i2c_write_reg(default_ct_overload_limit >> 8, 0x3b);
    i2c_write_reg((char)default_ct_overload_limit, 0x3c);
    i2c_write_reg(default_ct_overload_time, 0x3d);
    i2c_write_reg(default_phase_loss_enable, 0x3e);
    i2c_write_reg(default_phase_balance, 0x3f);
    i2c_write_reg(default_pid_profile, 0x5a);
    i2c_write_reg(default_profile1_gain_a, 0x5b);
    i2c_write_reg(default_profile1_gain_b, 0x5c);
    i2c_write_reg(default_profile2_gain_a, 0x5d);
    i2c_write_reg(default_profile2_gain_b, 0x5e);
    i2c_write_reg(default_profile3_gain_a, 0x5f);
    i2c_write_reg(default_profile3_gain_b, 0x60);
    i2c_write_reg(default_profile4_gain_a, 0x61);
    i2c_write_reg(default_profile4_gain_b, 0x62);
    i2c_write_reg(default_closed_loop_upper, 0x6e);
    i2c_write_reg(default_closed_loop_lower, 0x6f);
    i2c_write_reg(default_closed_loop_gain_high, 0x70);
    i2c_write_reg(default_closed_loop_gain_mid, 0x71);
    i2c_write_reg(default_closed_loop_gain_low, 0x72);
    i2c_write_reg(default_slave_address, 100);
    i2c_write_reg(default_baud_index >> 8, 0x65);
    i2c_write_reg((char)default_baud_index, 0x66);
    i2c_write_reg(default_frame_mode, 0x67);
    i2c_write_reg(default_comm_detection, 0x68);
    i2c_write_reg(default_runtime_hours >> 8, 0x97);
    i2c_write_reg((char)default_runtime_hours, 0x98);
    i2c_write_reg(default_runtime_minutes >> 8, 0x99);
    i2c_write_reg((char)default_runtime_minutes, 0x9a);
    i2c_write_reg(default_runtime_total >> 8, 0x9b);
    i2c_write_reg((char)default_runtime_total, 0x9c);
    i2c_write_reg(0x55, 5);
    i2c_write_reg(0x55, 6);
  }
  i2c_read_reg(&read_low, 7);
  i2c_read_reg(&read_high, 8);
  if (((char)read_low == 'f') || ((char)read_high == 'f')) {
    i2c_read_reg(&read_low, 0x1f);
    config_bank_b_emergency_stop = (char)read_low;
    i2c_read_reg(&read_low, 0x20);
    config_bank_b_feedback_mode = (char)read_low;
    i2c_read_reg(&read_low, 0x21);
    config_bank_b_input_mode = (char)read_low;
    i2c_read_reg(&read_low, 0x22);
    config_bank_b_auxiliary_mode = (char)read_low;
    i2c_read_reg(&read_low, 0x23);
    config_bank_b_output_phase = (char)read_low;
    i2c_read_reg(&read_low, 0x24);
    i2c_read_reg(&read_high, 0x25);
    *(volatile uint32_t *)&config_bank_b_remote_enable =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0x26);
    i2c_read_reg(&read_high, 0x27);
    *(volatile uint32_t *)&config_bank_b_start_phase =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xc9);
    i2c_read_reg(&read_high, 0xca);
    *(volatile uint32_t *)&config_bank_b_frequency_adjust =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xcb);
    i2c_read_reg(&read_high, 0xcc);
    *(volatile uint32_t *)&config_bank_b_current_calibration_a =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xcd);
    i2c_read_reg(&read_high, 0xce);
    *(volatile uint32_t *)&config_bank_b_current_calibration_b =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xcf);
    i2c_read_reg(&read_high, 0xd0);
    *(volatile uint32_t *)&config_bank_b_current_calibration_c =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xd1);
    i2c_read_reg(&read_high, 0xd2);
    *(volatile uint32_t *)&config_bank_b_field_calibration =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xd3);
    i2c_read_reg(&read_high, 0xd4);
    *(volatile uint32_t *)&config_bank_b_voltage_calibration =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xba);
    i2c_read_reg(&read_high, 0xbb);
    config_bank_b_access_status = (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xbc);
    i2c_read_reg(&read_high, 0xbd);
    *(volatile uint32_t *)&config_bank_b_auth_status =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
    i2c_read_reg(&read_low, 0xbe);
    i2c_read_reg(&read_high, 0xbf);
    *(volatile uint32_t *)&config_bank_b_state_code =
        (read_high & 0xff) + (read_low & 0xff) * 0x100;
  } else {
    /* —— 银行 B 无魔数：用默认区整组回写 —— */
    i2c_write_reg(config_bank_b_emergency_stop, 0x1f);
    i2c_write_reg(config_bank_b_feedback_mode, 0x20);
    i2c_write_reg(config_bank_b_input_mode, 0x21);
    i2c_write_reg(config_bank_b_auxiliary_mode, 0x22);
    i2c_write_reg(config_bank_b_output_phase, 0x23);
    i2c_write_reg(config_bank_b_remote_enable >> 8, 0x24);
    i2c_write_reg((char)config_bank_b_remote_enable, 0x25);
    i2c_write_reg(config_bank_b_start_phase >> 8, 0x26);
    i2c_write_reg((char)config_bank_b_start_phase, 0x27);
    i2c_write_reg(config_bank_b_frequency_adjust >> 8, 0xc9);
    i2c_write_reg((char)config_bank_b_frequency_adjust, 0xca);
    i2c_write_reg(config_bank_b_current_calibration_a >> 8, 0xcb);
    i2c_write_reg((char)config_bank_b_current_calibration_a, 0xcc);
    i2c_write_reg(config_bank_b_current_calibration_b >> 8, 0xcd);
    i2c_write_reg((char)config_bank_b_current_calibration_b, 0xce);
    i2c_write_reg(config_bank_b_current_calibration_c >> 8, 0xcf);
    i2c_write_reg((char)config_bank_b_current_calibration_c, 0xd0);
    i2c_write_reg(config_bank_b_field_calibration >> 8, 0xd1);
    i2c_write_reg((char)config_bank_b_field_calibration, 0xd2);
    i2c_write_reg(config_bank_b_voltage_calibration >> 8, 0xd3);
    i2c_write_reg((char)config_bank_b_voltage_calibration, 0xd4);
    i2c_write_reg(config_bank_b_auth_status >> 8, 0xbc);
    i2c_write_reg((char)config_bank_b_auth_status, 0xbd);
    i2c_write_reg(config_bank_b_state_code >> 8, 0xbe);
    i2c_write_reg((char)config_bank_b_state_code, 0xbf);
    i2c_write_reg(0x66, 7);
    i2c_write_reg(0x66, 8);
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
  /* —— 按控制方式选择活动增益对 → 状态槽(gain_a 电压量程)/状态槽(gain_b 电流量程) —— */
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

/* 参数 live→EEPROM 同步（认证通过后 parameters_sync_to_eeprom 调用；
 * 主循环/菜单修改参数时也会触发）
 * 结构：对每个参数比对 live(状态槽..) 与 EEPROM 缓存副本(状态槽..)，
 * 不等则更新缓存并 i2c_write_reg 写回芯片（16 位参数分高低字节：
 * *reg >> 8 写高字节，低字节写下一寄存器 (char)*reg）。
 * 寄存器号序列（节选）：
 * 0x0A..0x1F 基本参数 | 0x20..0x3F | 0x5A..0x62 | 0x64..0x68 | 0x6E..0x72
 * | 0x97..0x9C | 0xBA..0xBF 保护参数 | 0xC9..0xD4 PID/通讯参数
 * 局部：shadow = 当前参数的 EEPROM 镜像指针（16 位参数为 *(int*)shadow） */
static const eeprom_parameter_desc_t eeprom_parameter_table[] = {
    /* 基本参数 */
    {&parameter_control_mode, &eeprom_shadow_control_mode, 0x0A, PARAMETER_STORAGE_BYTE},
    {&parameter_transformer_ratio, &eeprom_shadow_transformer_ratio, 0x0B, PARAMETER_STORAGE_WORD},
    {&parameter_current_limit, &eeprom_shadow_current_limit, 0x0D, PARAMETER_STORAGE_WORD},
    {&parameter_soft_start_time, &eeprom_shadow_soft_start_time, 0x0F, PARAMETER_STORAGE_BYTE},
    {&parameter_voltage_limit, &eeprom_shadow_voltage_limit, 0x10, PARAMETER_STORAGE_WORD},
    {&parameter_soft_stop_time, &eeprom_shadow_soft_stop_time, 0x12, PARAMETER_STORAGE_BYTE},
    {&parameter_phase_limit, &eeprom_shadow_phase_limit, 0x13, PARAMETER_STORAGE_WORD},
    {&parameter_master_slave_offset, &eeprom_shadow_master_slave_offset, 0x15,
     PARAMETER_STORAGE_BYTE},
    {&parameter_current_range, &eeprom_shadow_current_range, 0x16, PARAMETER_STORAGE_WORD},
    {&parameter_voltage_range, &eeprom_shadow_voltage_range, 0x18, PARAMETER_STORAGE_WORD},
    {&parameter_control_method, &eeprom_shadow_control_method, 0x1A, PARAMETER_STORAGE_BYTE},
    {&parameter_start_mode, &eeprom_shadow_start_mode, 0x1B, PARAMETER_STORAGE_BYTE},
    {&parameter_phase_calib, &eeprom_shadow_phase_calib, 0x1C, PARAMETER_STORAGE_BYTE},
    {&parameter_edit_value, &eeprom_shadow_edit_value, 0x1D, PARAMETER_STORAGE_WORD},
    /* 保护参数 */
    {&parameter_emergency_stop, &eeprom_shadow_emergency_stop, 0x1F, PARAMETER_STORAGE_BYTE},
    {&parameter_feedback_mode, &eeprom_shadow_feedback_mode, 0x20, PARAMETER_STORAGE_BYTE},
    {&parameter_input_mode, &eeprom_shadow_input_mode, 0x21, PARAMETER_STORAGE_BYTE},
    {&parameter_auxiliary_mode, &eeprom_shadow_auxiliary_mode, 0x22, PARAMETER_STORAGE_BYTE},
    {&parameter_output_phase, &eeprom_shadow_output_phase, 0x23, PARAMETER_STORAGE_BYTE},
    {&parameter_remote_enable, &eeprom_shadow_remote_enable, 0x24, PARAMETER_STORAGE_WORD},
    {&parameter_start_phase, &eeprom_shadow_start_phase, 0x26, PARAMETER_STORAGE_WORD},
    {&parameter_overvoltage_limit, &eeprom_shadow_overvoltage_limit, 0x32, PARAMETER_STORAGE_WORD},
    {&parameter_overvoltage_time, &eeprom_shadow_overvoltage_time, 0x34, PARAMETER_STORAGE_BYTE},
    {&parameter_undervoltage_limit, &eeprom_shadow_undervoltage_limit, 0x35,
     PARAMETER_STORAGE_WORD},
    {&parameter_undervoltage_time, &eeprom_shadow_undervoltage_time, 0x37, PARAMETER_STORAGE_BYTE},
    {&parameter_if_overload_limit, &eeprom_shadow_if_overload_limit, 0x38, PARAMETER_STORAGE_WORD},
    {&parameter_if_overload_time, &eeprom_shadow_if_overload_time, 0x3A, PARAMETER_STORAGE_BYTE},
    {&parameter_ct_overload_limit, &eeprom_shadow_ct_overload_limit, 0x3B, PARAMETER_STORAGE_WORD},
    {&parameter_ct_overload_time, &eeprom_shadow_ct_overload_time, 0x3D, PARAMETER_STORAGE_BYTE},
    {&parameter_phase_loss_enable, &eeprom_shadow_phase_loss_enable, 0x3E, PARAMETER_STORAGE_BYTE},
    {&parameter_phase_balance, &eeprom_shadow_phase_balance, 0x3F, PARAMETER_STORAGE_BYTE},
    /* PID、闭环和通信参数 */
    {&parameter_pid_profile, &eeprom_shadow_pid_profile, 0x5A, PARAMETER_STORAGE_BYTE},
    {&parameter_profile1_gain_a, &eeprom_shadow_profile1_gain_a, 0x5B, PARAMETER_STORAGE_BYTE},
    {&parameter_profile1_gain_b, &eeprom_shadow_profile1_gain_b, 0x5C, PARAMETER_STORAGE_BYTE},
    {&parameter_profile2_gain_a, &eeprom_shadow_profile2_gain_a, 0x5D, PARAMETER_STORAGE_BYTE},
    {&parameter_profile2_gain_b, &eeprom_shadow_profile2_gain_b, 0x5E, PARAMETER_STORAGE_BYTE},
    {&parameter_profile3_gain_a, &eeprom_shadow_profile3_gain_a, 0x5F, PARAMETER_STORAGE_BYTE},
    {&parameter_profile3_gain_b, &eeprom_shadow_profile3_gain_b, 0x60, PARAMETER_STORAGE_BYTE},
    {&parameter_profile4_gain_a, &eeprom_shadow_profile4_gain_a, 0x61, PARAMETER_STORAGE_BYTE},
    {&parameter_profile4_gain_b, &eeprom_shadow_profile4_gain_b, 0x62, PARAMETER_STORAGE_BYTE},
    {&closed_loop_threshold_upper, &eeprom_shadow_closed_loop_upper, 0x6E, PARAMETER_STORAGE_BYTE},
    {&closed_loop_threshold_lower, &eeprom_shadow_closed_loop_lower, 0x6F, PARAMETER_STORAGE_BYTE},
    {&closed_loop_gain_high, &eeprom_shadow_closed_loop_gain_high, 0x70, PARAMETER_STORAGE_BYTE},
    {&closed_loop_gain_mid, &eeprom_shadow_closed_loop_gain_mid, 0x71, PARAMETER_STORAGE_BYTE},
    {&closed_loop_gain_low, &eeprom_shadow_closed_loop_gain_low, 0x72, PARAMETER_STORAGE_BYTE},
    {&communication_slave_address, &eeprom_shadow_slave_address, 0x64, PARAMETER_STORAGE_BYTE},
    {&communication_baud_index, &eeprom_shadow_baud_index, 0x65, PARAMETER_STORAGE_WORD},
    {&communication_frame_mode, &eeprom_shadow_frame_mode, 0x67, PARAMETER_STORAGE_BYTE},
    {&communication_detection, &eeprom_shadow_comm_detection, 0x68, PARAMETER_STORAGE_BYTE},
    /* 运行时和校准参数 */
    {&parameter_runtime_hours, &eeprom_shadow_runtime_hours, 0x97, PARAMETER_STORAGE_WORD},
    {&parameter_runtime_minutes, &eeprom_shadow_runtime_minutes, 0x99, PARAMETER_STORAGE_WORD},
    {&parameter_runtime_total, &eeprom_shadow_runtime_total, 0x9B, PARAMETER_STORAGE_WORD},
    {&parameter_frequency_adjust, &eeprom_shadow_frequency_adjust, 0xC9, PARAMETER_STORAGE_WORD},
    {&parameter_current_calibration_a, &eeprom_shadow_current_calibration_a, 0xCB,
     PARAMETER_STORAGE_WORD},
    {&parameter_current_calibration_b, &eeprom_shadow_current_calibration_b, 0xCD,
     PARAMETER_STORAGE_WORD},
    {&parameter_current_calibration_c, &eeprom_shadow_current_calibration_c, 0xCF,
     PARAMETER_STORAGE_WORD},
    {&parameter_field_calibration, &eeprom_shadow_field_calibration, 0xD1, PARAMETER_STORAGE_WORD},
    {&parameter_voltage_calibration, &eeprom_shadow_voltage_calibration, 0xD3,
     PARAMETER_STORAGE_WORD},
    {&parameter_access_status, &eeprom_shadow_access_status, 0xBA, PARAMETER_STORAGE_WORD},
    {&parameter_auth_status, &eeprom_shadow_auth_status, 0xBC, PARAMETER_STORAGE_WORD},
    {&parameter_state_code, &eeprom_shadow_state_code, 0xBE, PARAMETER_STORAGE_WORD}};

static uint32_t eeprom_parameter_read(volatile void *address,
                                      parameter_storage_width_t storage_width) {
  if (storage_width == PARAMETER_STORAGE_BYTE) {
    return *(volatile uint8_t *)address;
  }
  return *(volatile uint32_t *)address;
}

static void eeprom_parameter_write(volatile void *address, parameter_storage_width_t storage_width,
                                   uint32_t value) {
  if (storage_width == PARAMETER_STORAGE_BYTE) {
    *(volatile uint8_t *)address = (uint8_t)value;
  } else {
    *(volatile uint32_t *)address = value;
  }
}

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

void parameters_sync_to_eeprom(void) {
  uint32_t descriptor_index;
  uint32_t descriptor_count = sizeof(eeprom_parameter_table) / sizeof(eeprom_parameter_table[0]);

  for (descriptor_index = 0; descriptor_index < descriptor_count; descriptor_index++) {
    eeprom_sync_parameter(&eeprom_parameter_table[descriptor_index]);
  }
}
