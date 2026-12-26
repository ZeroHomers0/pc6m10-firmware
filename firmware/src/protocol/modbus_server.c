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

/* Modbus 单寄存器写入的有效值范围（均为闭区间端点）。 */
enum {
  MODBUS_CONTROL_MODE_MAX = 2,
  MODBUS_PARAMETER_RANGE_MIN = 10,
  MODBUS_PARAMETER_RANGE_MAX = 6000,
  MODBUS_TIME_MAX = 200,
  MODBUS_ANGLE_MAX = 180,
  MODBUS_MASTER_SLAVE_OFFSET_MIN = 40,
  MODBUS_MASTER_SLAVE_OFFSET_MAX = 160,
  MODBUS_CONTROL_METHOD_MAX = 2,
  MODBUS_START_MODE_MAX = 1,
  MODBUS_PHASE_LOSS_ENABLE_MAX = 1,
  MODBUS_PHASE_BALANCE_MAX = 60,
  MODBUS_PID_PROFILE_MIN = 1,
  MODBUS_PID_PROFILE_MAX = 4,
  MODBUS_PID_GAIN_MIN = 1,
  MODBUS_PID_GAIN_MAX = 128,
  MODBUS_PHASE_CALIB_MIN = 2,
  MODBUS_PHASE_CALIB_MAX = 199,
  MODBUS_CALIBRATION_MIN = 3500,
  MODBUS_CALIBRATION_MAX = 4500,
  MODBUS_FREQUENCY_REFERENCE_MAX = 1000,
  MODBUS_SLAVE_ADDRESS_MIN = 1,
  MODBUS_SLAVE_ADDRESS_MAX = 247,
  MODBUS_BAUD_INDEX_MAX = 7,
  MODBUS_FRAME_MODE_MAX = 3,
  MODBUS_COMMUNICATION_DETECTION_MAX = 1,
  MODBUS_EMERGENCY_STOP_MAX = 2,
  MODBUS_AUXILIARY_MODE_MAX = 2,
  MODBUS_FEEDBACK_MODE_MAX = 1,
  MODBUS_INPUT_MODE_MAX = 1,
  MODBUS_OUTPUT_PHASE_MAX = 1,
  MODBUS_REMOTE_ENABLE_MAX = 100,
  MODBUS_RUN_STOP_STATE_MAX = 1
};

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

/* Modbus RTU 帧处理主函数：检查帧状态与从站地址，校验
 * CRC，并分发读保持/写单/写多寄存器功能码及异常应答。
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

  if (rx_frame[1] != MODBUS_FUNCTION_READ_HOLDING_REGISTERS &&
      rx_frame[1] != MODBUS_FUNCTION_WRITE_SINGLE_REGISTER &&
      rx_frame[1] != MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS) {
    tx_frame[0] = *slave_address;
    tx_frame[1] = (uint8_t)(rx_frame[1] + MODBUS_FUNCTION_EXCEPTION_FLAG);
    tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_FUNCTION;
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
    tx_frame[1] = (uint8_t)(rx_frame[1] + MODBUS_FUNCTION_EXCEPTION_FLAG);
    tx_frame[2] = MODBUS_EXCEPTION_SLAVE_DEVICE_FAILURE; /* CRC 校验失败 */
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
    tx_frame[3] = frame_crc & 0xff;
    tx_frame[4] = frame_crc >> 8;
    uart3_tx_byte(5);
    return;
  }

  /* ================= 5) 写单寄存器（53 分支） ================= */
  if (rx_frame[1] == MODBUS_FUNCTION_WRITE_SINGLE_REGISTER) {

    if (rx_frame[2] != MODBUS_REGISTER_ADDRESS_HIGH_BYTE) {
      goto invalid_register_address;
    }

    if (!((rx_frame[3] >= MODBUS_REG_CONTROL_MODE &&
           rx_frame[3] <= MODBUS_REG_CURRENT_CALIBRATION_C_ALIAS) ||
          (rx_frame[3] >= MODBUS_REG_RUNTIME_CURRENT_MINUTE &&
           rx_frame[3] <= MODBUS_REG_OUTPUT_REFERENCE) ||
          (rx_frame[3] >= MODBUS_REG_SLAVE_ADDRESS && rx_frame[3] <= MODBUS_REG_START_PHASE))) {
      goto invalid_register_address;
    }
    write_value = ((uint32_t)rx_frame[4] << 8) | (uint32_t)rx_frame[5];
    *write_value_cache = write_value;
    switch (rx_frame[3]) {
    case MODBUS_REG_CONTROL_MODE: /* 控制方式（uint8_t 参数，0..2） */
      if (write_value > MODBUS_CONTROL_MODE_MAX) {
        goto invalid_register_value;
      }
      parameter_control_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_VOLTAGE_RANGE:
      if (write_value < MODBUS_PARAMETER_RANGE_MIN || write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_voltage_range = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_RANGE:
      if (write_value < MODBUS_PARAMETER_RANGE_MIN || write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_current_range = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_TRANSFORMER_RATIO:
      if (write_value < MODBUS_PARAMETER_RANGE_MIN || write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_transformer_ratio = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_VOLTAGE_LIMIT:
      if (write_value < MODBUS_PARAMETER_RANGE_MIN || write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_voltage_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_LIMIT:
      if (write_value < MODBUS_PARAMETER_RANGE_MIN || write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_current_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_SOFT_START_TIME:
      if (write_value > MODBUS_TIME_MAX) {
        goto invalid_register_value;
      }
      parameter_soft_start_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_SOFT_STOP_TIME:
      if (write_value > MODBUS_TIME_MAX) {
        goto invalid_register_value;
      }
      parameter_soft_stop_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_PHASE_LIMIT:
      if (write_value > MODBUS_ANGLE_MAX) {
        goto invalid_register_value;
      }
      parameter_phase_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_MASTER_SLAVE_OFFSET:
      if (write_value < MODBUS_MASTER_SLAVE_OFFSET_MIN ||
          write_value > MODBUS_MASTER_SLAVE_OFFSET_MAX) {
        goto invalid_register_value;
      }
      parameter_master_slave_offset = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CONTROL_METHOD:
      if (write_value > MODBUS_CONTROL_METHOD_MAX) {
        goto invalid_register_value;
      }
      parameter_control_method = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_START_MODE:
      if (write_value > MODBUS_START_MODE_MAX) {
        goto invalid_register_value;
      }
      parameter_start_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_OVERVOLTAGE_LIMIT:
      if (write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_overvoltage_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_OVERVOLTAGE_TIME:
      if (write_value > MODBUS_TIME_MAX) {
        goto invalid_register_value;
      }
      parameter_overvoltage_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_UNDERVOLTAGE_LIMIT:
      if (write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_undervoltage_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_UNDERVOLTAGE_TIME:
      if (write_value > MODBUS_TIME_MAX) {
        goto invalid_register_value;
      }
      parameter_undervoltage_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_IF_OVERLOAD_LIMIT:
      if (write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_if_overload_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_IF_OVERLOAD_TIME:
      if (write_value > MODBUS_TIME_MAX) {
        goto invalid_register_value;
      }
      parameter_if_overload_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CT_OVERLOAD_LIMIT:
      if (write_value > MODBUS_PARAMETER_RANGE_MAX) {
        goto invalid_register_value;
      }
      parameter_ct_overload_limit = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CT_OVERLOAD_TIME:
      if (write_value > MODBUS_TIME_MAX) {
        goto invalid_register_value;
      }
      parameter_ct_overload_time = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_PHASE_LOSS_ENABLE:
      if (write_value > MODBUS_PHASE_LOSS_ENABLE_MAX) {
        goto invalid_register_value;
      }
      parameter_phase_loss_enable = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_PHASE_BALANCE:
      if (write_value > MODBUS_PHASE_BALANCE_MAX) {
        goto invalid_register_value;
      }
      parameter_phase_balance = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_PID_PROFILE: /* PID 曲线组（1..4）+ 对应增益组复制到活动槽 */
      if (write_value < MODBUS_PID_PROFILE_MIN || write_value > MODBUS_PID_PROFILE_MAX) {
        goto invalid_register_value;
      }
      parameter_pid_profile = (uint8_t)write_value;
      reload_active_pid_gains();
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_PID_PROFILE4_GAIN_A: /* 第4组增益1（1..128）；重装当前组两个活动增益 */
      if (write_value < MODBUS_PID_GAIN_MIN || write_value > MODBUS_PID_GAIN_MAX) {
        goto invalid_register_value;
      }
      parameter_profile4_gain_a = (uint8_t)write_value;
      reload_active_pid_gains();
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_PID_PROFILE4_GAIN_B: /* 第4组增益2（1..128）；重装当前组两个活动增益 */
      if (write_value < MODBUS_PID_GAIN_MIN || write_value > MODBUS_PID_GAIN_MAX) {
        goto invalid_register_value;
      }
      parameter_profile4_gain_b = (uint8_t)write_value;
      reload_active_pid_gains();
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_PHASE_CALIB:
      if (write_value < MODBUS_PHASE_CALIB_MIN || write_value > MODBUS_PHASE_CALIB_MAX) {
        goto invalid_register_value;
      }
      parameter_phase_calib = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_CALIBRATION_A_ALIAS:
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_current_calibration_a = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_CALIBRATION_B_ALIAS:
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_current_calibration_b = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_CALIBRATION_C_ALIAS:
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_current_calibration_c = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_RUNTIME_CURRENT_MINUTE:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_current_minute = 0;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_RUNTIME_CURRENT_HOUR:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_current_hour = 0;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_RUNTIME_TOTAL_MINUTE:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_total_minute = 0;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_RUNTIME_TOTAL_HOUR:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      runtime_total_hour = 0;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_OUTPUT_FAULT_FLAGS:
      if (write_value != 0) {
        goto invalid_register_value;
      }
      output_fault_flags = 0;
      break;
    case MODBUS_REG_CONFIG_MAGIC_CLEAR: /* 写 0 清除 EEPROM 配置魔数（无参数同步） */
      if (write_value != 0) {
        goto invalid_register_value;
      }
      break;
    case MODBUS_REG_RUN_STOP_STATE:
      if (write_value > MODBUS_RUN_STOP_STATE_MAX) {
        goto invalid_register_value;
      }
      run_stop_state = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_OUTPUT_REFERENCE: /* 单写路径写入 frequency_reference */
      if (write_value > MODBUS_FREQUENCY_REFERENCE_MAX) {
        goto invalid_register_value;
      }
      frequency_reference = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_SLAVE_ADDRESS:
      if (write_value < MODBUS_SLAVE_ADDRESS_MIN || write_value > MODBUS_SLAVE_ADDRESS_MAX) {
        goto invalid_register_value;
      }
      *slave_address = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_BAUD_INDEX:
      if (write_value > MODBUS_BAUD_INDEX_MAX) {
        goto invalid_register_value;
      }
      communication_baud_index = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_FRAME_MODE:
      if (write_value > MODBUS_FRAME_MODE_MAX) {
        goto invalid_register_value;
      }
      communication_frame_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_COMMUNICATION_DETECTION:
      if (write_value > MODBUS_COMMUNICATION_DETECTION_MAX) {
        goto invalid_register_value;
      }
      communication_detection = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_CALIBRATION_A:
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_current_calibration_a = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_CALIBRATION_B:
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_current_calibration_b = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_CURRENT_CALIBRATION_C:
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_current_calibration_c = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_FIELD_CALIBRATION:
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_field_calibration = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_VOLTAGE_CALIBRATION: /* 电压校准参数 */
      if (write_value < MODBUS_CALIBRATION_MIN || write_value > MODBUS_CALIBRATION_MAX) {
        goto invalid_register_value;
      }
      parameter_voltage_calibration = write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_EMERGENCY_STOP:
      if (write_value > MODBUS_EMERGENCY_STOP_MAX) {
        goto invalid_register_value;
      }
      parameter_emergency_stop = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_AUXILIARY_MODE:
      if (write_value > MODBUS_AUXILIARY_MODE_MAX) {
        goto invalid_register_value;
      }
      parameter_auxiliary_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_FEEDBACK_MODE:
      if (write_value > MODBUS_FEEDBACK_MODE_MAX) {
        goto invalid_register_value;
      }
      parameter_feedback_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_INPUT_MODE:
      if (write_value > MODBUS_INPUT_MODE_MAX) {
        goto invalid_register_value;
      }
      parameter_input_mode = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_OUTPUT_PHASE:
      if (write_value > MODBUS_OUTPUT_PHASE_MAX) {
        goto invalid_register_value;
      }
      parameter_output_phase = (uint8_t)write_value;
      parameters_sync_to_eeprom();
      break;
    case MODBUS_REG_REMOTE_ENABLE: /* 远程使能：值<=100；非 0 → bsp_gpio_p0_20_set(1)，0 → (0) */
      if (write_value > MODBUS_REMOTE_ENABLE_MAX) {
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
    case MODBUS_REG_START_PHASE:
      if (write_value > MODBUS_ANGLE_MAX) {
        goto invalid_register_value;
      }
      parameter_start_phase = write_value;
      parameters_sync_to_eeprom();
      break;
    default:
      goto invalid_register_address;
    }
    /* 正常写响应：[地址,功能码,地址高字节,register_address,val_hi,val_lo,CRC16] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = MODBUS_FUNCTION_WRITE_SINGLE_REGISTER;
    tx_frame[2] = MODBUS_REGISTER_ADDRESS_HIGH_BYTE;
    tx_frame[3] = rx_frame[3];
    tx_frame[4] = (uint8_t)(write_value >> 8);
    tx_frame[5] = (uint8_t)(write_value & 0xff);
    frame_crc = crc16_compute((uint8_t *)tx_frame, 6);
    tx_frame[6] = frame_crc & 0xff;
    tx_frame[7] = frame_crc >> 8;
    uart3_tx_byte(8);
    if (rx_frame[3] == MODBUS_REG_CONFIG_MAGIC_CLEAR) {
      i2c_write_reg(0, EEPROM_REG_BANK_A_MAGIC_FIRST);
      i2c_write_reg(0, EEPROM_REG_BANK_A_MAGIC_SECOND);
    }
    if (rx_frame[3] == MODBUS_REG_OUTPUT_FAULT_FLAGS ||
        rx_frame[3] == MODBUS_REG_CONFIG_MAGIC_CLEAR) {
      for (;;) {
      }
    }
    return;

  invalid_register_address: /* 非法寄存器地址 → 异常响应 [地址,异常功能码,异常码] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = MODBUS_FUNCTION_WRITE_SINGLE_REGISTER_EXCEPTION;
    tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
    tx_frame[3] = frame_crc & 0xff;
    tx_frame[4] = frame_crc >> 8;
    uart3_tx_byte(5);
    return;

  invalid_register_value: /* 值越界 → 异常响应 [地址,异常功能码,异常码] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = MODBUS_FUNCTION_WRITE_SINGLE_REGISTER_EXCEPTION;
    tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
    frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
    tx_frame[3] = frame_crc & 0xff;
    tx_frame[4] = frame_crc >> 8;
    uart3_tx_byte(5);
    return;
  }

  /* ================= 6) 写多寄存器 ================= */
  if (rx_frame[1] == MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS) {
    if (rx_frame[2] != MODBUS_REGISTER_ADDRESS_HIGH_BYTE) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS_EXCEPTION;
      tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    register_address = (uint32_t)rx_frame[3];
    modbus_start_register = register_address;
    modbus_register_index = register_address - 1;
    if (register_address == 0 || register_address > MODBUS_REG_START_PHASE) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS_EXCEPTION;
      tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS; /* 非法地址 */
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    register_count = ((uint32_t)rx_frame[4] << 8) | (uint32_t)rx_frame[5];
    modbus_transfer_count = register_count; /* 地址有效后记录请求数量。 */
    if (register_count != 0 && register_count <= MODBUS_WRITE_REGISTER_COUNT) {
      modbus_data_length = rx_frame[6]; /* 数量有效后记录数据字节数。 */
    }
    if (register_count == 0 || register_count > MODBUS_WRITE_REGISTER_COUNT ||
        modbus_data_length != (register_count << 1)) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS_EXCEPTION;
      tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE; /* 非法数量/字节数 */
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
    /* 响应：[地址,功能码,地址高字节,起始reg,数量_hi,数量_lo,CRC16] */
    tx_frame[0] = *slave_address;
    tx_frame[1] = MODBUS_FUNCTION_WRITE_MULTIPLE_REGISTERS;
    tx_frame[2] = MODBUS_REGISTER_ADDRESS_HIGH_BYTE;
    tx_frame[3] = (uint8_t)register_address;
    tx_frame[4] = (uint8_t)(register_count >> 8);
    tx_frame[5] = (uint8_t)(register_count & 0xff);
    frame_crc = crc16_compute((uint8_t *)tx_frame, 6);
    tx_frame[6] = frame_crc & 0xff;
    tx_frame[7] = frame_crc >> 8;
    uart3_tx_byte(8);
    return;
  }

  /* ================= 7) 读保持寄存器 ================= */
  if (rx_frame[1] == MODBUS_FUNCTION_READ_HOLDING_REGISTERS) {
    if (rx_frame[2] != MODBUS_REGISTER_ADDRESS_HIGH_BYTE) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = MODBUS_FUNCTION_READ_HOLDING_REGISTERS_EXCEPTION;
      tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    register_address = (uint32_t)rx_frame[3];
    modbus_start_register = register_address; /* 更新寄存器起始地址。 */
    modbus_register_index = register_address - 1;
    if (register_address == 0 || register_address > MODBUS_REG_OUTPUT_DIVISOR) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = MODBUS_FUNCTION_READ_HOLDING_REGISTERS_EXCEPTION;
      tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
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
    if (register_count == 0 || modbus_transfer_count > MODBUS_READ_REGISTER_COUNT) {
      tx_frame[0] = *slave_address;
      tx_frame[1] = MODBUS_FUNCTION_READ_HOLDING_REGISTERS_EXCEPTION;
      tx_frame[2] = MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
      frame_crc = crc16_compute((uint8_t *)tx_frame, 3);
      tx_frame[3] = frame_crc & 0xff;
      tx_frame[4] = frame_crc >> 8;
      uart3_tx_byte(5);
      return;
    }
    tx_frame[0] = *slave_address;
    tx_frame[1] = MODBUS_FUNCTION_READ_HOLDING_REGISTERS;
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
