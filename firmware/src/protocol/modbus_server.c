/* Modbus RTU 从站帧解析、校验与功能码分发。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "bsp/gpio.h"
#include "drivers/i2c.h"
#include "drivers/uart3.h"
#include "protocol/crc16.h"
#include "protocol/modbus.h"
#include "app/parameters.h"

/* 根据当前 PID 曲线组重新加载两个活动增益参数。 */
static void reload_active_pid_gains(void) {
  if (parameter_pid_profile == 1) {
    parameter_active_gain_a = parameter_profile1_gain_a;
    parameter_active_gain_b = parameter_profile1_gain_b;
  }
  if (parameter_pid_profile == 2) {
    parameter_active_gain_a = parameter_profile2_gain_a;
    parameter_active_gain_b = parameter_profile2_gain_b;
  }
  if (parameter_pid_profile == 3) {
    parameter_active_gain_a = parameter_profile3_gain_a;
    parameter_active_gain_b = parameter_profile3_gain_b;
  }
  if (parameter_pid_profile == 4) {
    parameter_active_gain_a = parameter_profile4_gain_a;
    parameter_active_gain_b = parameter_profile4_gain_b;
  }
}

/* Modbus RTU 帧处理主函数：检查帧状态与从站地址，校验 CRC，并分发 0x03/0x06/0x10 功能码及异常应答。
 */
void modbus_process_frame(int arg) {
  volatile uint8_t *const frame_state = &modbus_frame_state;
  volatile uint8_t *const frame_length = &modbus_frame_length;
  volatile uint8_t *const slave_address = &communication_slave_address;
  volatile uint32_t *const write_value_cache = &modbus_write_value_cache;
  uint8_t *const rx_frame = modbus_rx_frame_buffer;
  uint8_t *const tx_frame = modbus_tx_frame_buffer;
  uint16_t frame_crc;
  uint32_t write_value;
  uint32_t register_address, register_count;
  uint32_t index;
  (void)arg;

  /* 1) 帧态门控 */
  if (*frame_state == 1) {
    uart3_global_tick = 0;
    return;
  }
  if (*frame_state != 5) {
    return;
  }
  uart3_rx_timeout = 0;
  uart3_global_tick = 0;

  /* 2) 从站地址匹配 */
  if (rx_frame[0] != *slave_address) {
    fio_clear(FIO1, 0x20000000);
    *frame_state = 0;
    UART3->IER = UART3->IER | 1;
    return;
  }

  if (rx_frame[1] != 0x03 && rx_frame[1] != 0x06 && rx_frame[1] != 0x10) {
    tx_frame[0] = *slave_address;
    tx_frame[1] = (uint8_t)(rx_frame[1] + 0x80);
    tx_frame[2] = 0x01;
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
    tx_frame[3] = frame_crc & 0xff;
    tx_frame[4] = frame_crc >> 8;
    uart3_tx_byte(5);
    return;
  }

  /* 4) CRC 校验（帧末两字节 vs 计算值） */
  write_value = (uint32_t)*frame_length;
  frame_crc = crc16_compute((uint8_t *)rx_frame, write_value - 2);

  modbus_input_crc_cache = frame_crc;
  modbus_input_crc_copy[write_value - 1] = (uint8_t)(frame_crc >> 8);
  modbus_input_crc_copy[write_value - 2] = (uint8_t)frame_crc;
  if (modbus_input_crc_copy[write_value - 1] != rx_frame[write_value - 1] ||
      modbus_input_crc_copy[write_value - 2] != rx_frame[write_value - 2]) {
    tx_frame[0] = *slave_address;
    tx_frame[1] = (uint8_t)(rx_frame[1] + 0x80);
    tx_frame[2] = 0x04;
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
    tx_frame[3] = frame_crc & 0xff;
    tx_frame[4] = frame_crc >> 8;
    uart3_tx_byte(5);
    return;
  }

  /* ================= 5) 0x06 写单寄存器（53 分支） ================= */
  if (rx_frame[1] == 0x06) {

    if (rx_frame[2] != 0x10) {
      goto invalid_register_address;
    }

    if (!((rx_frame[3] >= 0x01 && rx_frame[3] <= 0x1d) ||
          (rx_frame[3] >= 0x21 && rx_frame[3] <= 0x28) ||
          (rx_frame[3] >= 0x2f && rx_frame[3] <= 0x3e))) {
      goto invalid_register_address;
    }
    write_value = ((uint32_t)rx_frame[4] << 8) | (uint32_t)rx_frame[5];
    *write_value_cache = write_value;
    switch (rx_frame[3]) {
    case 0x01: /* 控制方式（uint8_t 参数，值<3） */
      if (write_value >= 3) {
        goto invalid_register_value;
      }
      parameter_control_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x02:
      if (write_value > 6000 || write_value <= 9) {
        goto invalid_register_value;
      }
      parameter_voltage_range = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x03:
      if (write_value > 6000 || write_value <= 9) {
        goto invalid_register_value;
      }
      parameter_current_range = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x04:
      if (write_value > 6000 || write_value <= 9) {
        goto invalid_register_value;
      }
      parameter_transformer_ratio = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x05:
      if (write_value > 6000 || write_value <= 9) {
        goto invalid_register_value;
      }
      parameter_voltage_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x06:
      if (write_value > 6000 || write_value <= 9) {
        goto invalid_register_value;
      }
      parameter_current_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x07:
      if (write_value >= 201) {
        goto invalid_register_value;
      }
      parameter_soft_start_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x08:
      if (write_value >= 201) {
        goto invalid_register_value;
      }
      parameter_soft_stop_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x09:
      if (write_value >= 181) {
        goto invalid_register_value;
      }
      parameter_phase_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x0A:
      if (write_value >= 161 || write_value <= 39) {
        goto invalid_register_value;
      }
      parameter_master_slave_offset = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x0B:
      if (write_value >= 3) {
        goto invalid_register_value;
      }
      parameter_control_method = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x0C:
      if (write_value >= 2) {
        goto invalid_register_value;
      }
      parameter_start_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x0D:
      if (write_value >= 6001) {
        goto invalid_register_value;
      }
      parameter_overvoltage_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x0E:
      if (write_value >= 201) {
        goto invalid_register_value;
      }
      parameter_overvoltage_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x0F:
      if (write_value >= 6001) {
        goto invalid_register_value;
      }
      parameter_undervoltage_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x10:
      if (write_value >= 201) {
        goto invalid_register_value;
      }
      parameter_undervoltage_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x11:
      if (write_value >= 6001) {
        goto invalid_register_value;
      }
      parameter_if_overload_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x12:
      if (write_value >= 201) {
        goto invalid_register_value;
      }
      parameter_if_overload_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x13:
      if (write_value >= 6001) {
        goto invalid_register_value;
      }
      parameter_ct_overload_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x14:
      if (write_value >= 201) {
        goto invalid_register_value;
      }
      parameter_ct_overload_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x15:
      if (write_value >= 2) {
        goto invalid_register_value;
      }
      parameter_phase_loss_enable = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x16:
      if (write_value >= 61) {
        goto invalid_register_value;
      }
      parameter_phase_balance = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x17: /* 控制方式（1..4）+ 对应增益组复制到活动槽 */
      if (write_value >= 5 || write_value == 0) {
        goto invalid_register_value;
      }
      parameter_pid_profile = (uint8_t)write_value;
      reload_active_pid_gains();
      parameters_sync_to_eeprom();
      break;
    case 0x18: /* 第4组增益1（1..128）；重装当前组两个活动增益 */
      if (write_value >= 129 || write_value == 0) {
        goto invalid_register_value;
      }
      parameter_profile4_gain_a = (uint8_t)write_value;
      reload_active_pid_gains();
      parameters_sync_to_eeprom();
      break;
    case 0x19: /* 第4组增益2（1..128）；重装当前组两个活动增益 */
      if (write_value >= 129 || write_value == 0) {
        goto invalid_register_value;
      }
      parameter_profile4_gain_b = (uint8_t)write_value;
      reload_active_pid_gains();
      parameters_sync_to_eeprom();
      break;
    case 0x1A:
      if (write_value >= 200 || write_value <= 1) {
        goto invalid_register_value;
      }
      parameter_phase_calib = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x1B:
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_current_calibration_a = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x1C:
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_current_calibration_b = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x1D:
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_current_calibration_c = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x21:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_current_minute = 0;
      parameters_sync_to_eeprom();
      break;
    case 0x22:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_current_hour = 0;
      parameters_sync_to_eeprom();
      break;
    case 0x23:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_total_minute = 0;
      parameters_sync_to_eeprom();
      break;
    case 0x24:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_total_hour = 0;
      parameters_sync_to_eeprom();
      break;
    case 0x25:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      output_fault_flags = 0;
      break;
    case 0x26: /* 特殊：仅允许写 0 → i2c_write_reg(0,5/6)（无 param_sync） */
      if (write_value != 0) {
        goto invalid_register_value;
      }
      break;
    case 0x27:
      if (write_value >= 2) {
        goto invalid_register_value;
      }
      run_stop_state = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x28:
      if (write_value > 1000) {
        goto invalid_register_value;
      }
      frequency_reference = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x2F:
      if (write_value >= 248 || write_value == 0) {
        goto invalid_register_value;
      }
      *slave_address = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x30:
      if (write_value >= 8) {
        goto invalid_register_value;
      }
      communication_baud_index = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x31:
      if (write_value >= 4) {
        goto invalid_register_value;
      }
      communication_frame_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x32:
      if (write_value >= 2) {
        goto invalid_register_value;
      }
      communication_detection = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x33:
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_current_calibration_a = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x34:
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_current_calibration_b = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x35:
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_current_calibration_c = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x36:
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_field_calibration = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x37: /* 寄存器 0x1037：电压校准参数 */
      if (write_value >= 4501 || write_value <= 3499) {
        goto invalid_register_value;
      }
      parameter_voltage_calibration = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x38:
      if (write_value >= 3) {
        goto invalid_register_value;
      }
      parameter_emergency_stop = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x39:
      if (write_value >= 3) {
        goto invalid_register_value;
      }
      parameter_auxiliary_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x3A:
      if (write_value >= 2) {
        goto invalid_register_value;
      }
      parameter_feedback_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x3B:
      if (write_value >= 2) {
        goto invalid_register_value;
      }
      parameter_input_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x3C:
      if (write_value >= 2) {
        goto invalid_register_value;
      }
      parameter_output_phase = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x3D: /* 远程使能：值<101；非 0 → bsp_gpio_p0_20_set(1)，0 → (0) */
      if (write_value >= 101) {
        goto invalid_register_value;
      }
      if (write_value != 0) {
        bsp_gpio_p0_20_set(1);
      } else {
        bsp_gpio_p0_20_set(0);
      }
      parameter_remote_enable = write_value;
      parameters_sync_to_eeprom();
      break;
    case 0x3E:
      if (write_value >= 181) {
        goto invalid_register_value;
      }
      parameter_start_phase = write_value;
      parameters_sync_to_eeprom();
      break;
    default:
      goto invalid_register_address;
    }
    /* 正常写响应：[地址,0x06,0x10,register_address,val_hi,val_lo,CRC16] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = 0x06;
    tx_frame[2] = 0x10;
    tx_frame[3] = rx_frame[3];
    tx_frame[4] = (uint8_t)(write_value >> 8);
    tx_frame[5] = (uint8_t)(write_value & 0xff);
    frame_crc = crc16_compute((uint8_t *)tx_frame, 6);
    tx_frame[6] = frame_crc & 0xff;
    tx_frame[7] = frame_crc >> 8;
    uart3_tx_byte(8);
    if (rx_frame[3] == 0x26) {
      i2c_write_reg(0, 5);
      i2c_write_reg(0, 6);
    }
    if (rx_frame[3] == 0x25 || rx_frame[3] == 0x26) {
      for (;;) {
      }
    }
    return;

  invalid_register_address: /* 非法寄存器地址 → 异常响应 [地址,0x86,0x02] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = 0x86;
    tx_frame[2] = 0x02;
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
    tx_frame[3] = frame_crc & 0xff;
    tx_frame[4] = frame_crc >> 8;
    uart3_tx_byte(5);
    return;

  invalid_register_value: /* 值越界 → 异常响应 [地址,0x86,0x03] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = 0x86;
    tx_frame[2] = 0x03;
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
    tx_frame[3] = frame_crc & 0xff;
    tx_frame[4] = frame_crc >> 8;
    uart3_tx_byte(5);
    return;
  }

  /* ================= 6) 0x10 写多寄存器 ================= */
  if (rx_frame[1] == 0x10) {
    if (rx_frame[2] != 0x10) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = 0x90;
      tx_frame[2] = 0x02;
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    register_address = (uint32_t)rx_frame[3];
    modbus_start_register = register_address;
    modbus_register_index = register_address - 1;
    if (register_address == 0 || register_address > 0x3E) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = 0x90;
      tx_frame[2] = 0x02; /* 非法地址 */
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    register_count = ((uint32_t)rx_frame[4] << 8) | (uint32_t)rx_frame[5];
    modbus_transfer_count = register_count; /* 地址有效后记录请求数量。 */
    if (register_count != 0 && register_count <= 0x3E) {
      modbus_data_length = rx_frame[6]; /* 数量有效后记录数据字节数。 */
    }
    if (register_count == 0 || register_count > 0x3E ||
        modbus_data_length != (register_count << 1)) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = 0x90;
      tx_frame[2] = 0x03; /* 非法数量/字节数 */
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    modbus_data_offset = 0;
    while (modbus_data_offset < modbus_transfer_count) {
      index = modbus_data_offset;
      write_value = ((uint32_t)rx_frame[7 + index * 2] << 8) | (uint32_t)rx_frame[8 + index * 2];
      modbus_register_value = write_value;
      modbus_write_registers((uint32_t *)&modbus_register_value, modbus_register_index);
      modbus_data_offset = modbus_data_offset + 1;
      modbus_register_index = modbus_register_index + 1;
    }
    /* 响应：[地址,0x10,0x10,起始reg,数量_hi,数量_lo,CRC16] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = 0x10;
    tx_frame[2] = 0x10;
    tx_frame[3] = (uint8_t)register_address;
    tx_frame[4] = (uint8_t)(register_count >> 8);
    tx_frame[5] = (uint8_t)(register_count & 0xff);
    frame_crc = crc16_compute((uint8_t *)tx_frame, 6);
    tx_frame[6] = frame_crc & 0xff;
    tx_frame[7] = frame_crc >> 8;
    uart3_tx_byte(8);
    return;
  }

  /* ================= 7) 0x03 读保持寄存器 ================= */
  if (rx_frame[1] == 0x03) {
    if (rx_frame[2] != 0x10) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = 0x83;
      tx_frame[2] = 0x02;
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    register_address = (uint32_t)rx_frame[3];
    modbus_start_register = register_address; /* 更新寄存器起始地址。 */
    modbus_register_index = register_address - 1;
    if (register_address == 0 || register_address > 0x3F) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = 0x83;
      tx_frame[2] = 0x02;
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    register_count = ((uint32_t)rx_frame[4] << 8) | (uint32_t)rx_frame[5];
    modbus_request_count = register_count; /* 更新寄存器请求数量。 */
    modbus_data_length = register_count << 1;
    modbus_transfer_count = modbus_register_index + register_count;
    if (register_count == 0 || modbus_transfer_count > 0x3F) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = 0x83;
      tx_frame[2] = 0x03;
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    tx_frame[0] = *slave_address;
    tx_frame[1] = 0x03;
    tx_frame[2] = (uint8_t)(register_count << 1);

    modbus_data_length = modbus_data_length + 3;
    modbus_data_offset = 0;
    while (modbus_data_offset < modbus_data_length) {
      index = modbus_data_offset;

      modbus_read_register((uint32_t *)&modbus_register_value, modbus_register_index);
      write_value = (uint32_t) * (uint16_t *)&modbus_register_value;
      tx_frame[3 + index] = (uint8_t)(write_value >> 8);
      tx_frame[4 + index] = (uint8_t)(write_value & 0xff);
      modbus_data_offset = modbus_data_offset + 2;
      modbus_register_index = modbus_register_index + 1;
    }
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3 + register_count * 2);
    tx_frame[3 + register_count * 2] = frame_crc & 0xff;
    tx_frame[4 + register_count * 2] = frame_crc >> 8;
    uart3_tx_byte(5 + register_count * 2);
    return;
  }

  /* 8) 兜底帧尾：结构不符 */
  fio_clear(FIO1, 0x20000000);
  *frame_state = 0;
  UART3->IER = UART3->IER | 1;
  return;
}
