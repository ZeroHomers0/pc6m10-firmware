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
#include "modbus_server_internal.h"
#include "app/parameters.h"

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
    modbus_single_write_result_t write_result =
        modbus_execute_single_write(rx_frame[3], write_value);
    if (write_result == MODBUS_SINGLE_WRITE_INVALID_ADDRESS) {
      goto invalid_register_address;
    }
    if (write_result == MODBUS_SINGLE_WRITE_INVALID_VALUE) {
      goto invalid_register_value;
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
