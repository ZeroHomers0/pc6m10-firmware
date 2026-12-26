/* UART3 驱动：初始化、字节发送、接收中断、超时监控与帧组装。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "drivers/uart3.h"

/* 根据波特率索引返回 UART3 分频系数，非法索引返回 0。 */
static uint32_t uart3_baud_factor(uint32_t baud_index) {
  switch (baud_index) {
  case 0:
  case 1:
  case 2:
    return UART3_BAUD_FACTOR_0;
  case 3:
    return UART3_BAUD_FACTOR_3;
  case 4:
    return UART3_BAUD_FACTOR_4;
  case 5:
    return UART3_BAUD_FACTOR_5;
  case 6:
    return UART3_BAUD_FACTOR_6;
  case 7:
    return UART3_BAUD_FACTOR_7;
  default:
    return 0;
  }
}

/* 仅计算分频值；非法索引时保留调用者传入的默认值。 */
static uint32_t uart3_select_baud_divisor(uint32_t fallback_divisor) {
  uint32_t baud_index = communication_baud_index;
  uint32_t baud_factor = uart3_baud_factor(baud_index);
  int baud_rate;

  if (baud_factor == 0) {
    return fallback_divisor;
  }
  baud_rate = *(volatile int *)(uart3_baud_rate_table_base + baud_index * 4);
  return (uint32_t)(uint16_t)((uint64_t)uart3_peripheral_clock /
                              ((uint64_t)(uint32_t)(baud_rate * baud_factor) / 1000));
}

/* DLAB 已由调用者置位；写入顺序保持为高字节 DLM、低字节 DLL。 */
static void uart3_write_baud_divisor(uint32_t divisor) {
  UART3->DLM = (uint8_t)(divisor + ((uint32_t)((int)divisor >> 0x1f) >> 0x18) >> 8);
  UART3->DLL = (uint8_t)divisor;
}

/* 初始化 UART3：配置引脚、时钟、帧格式、波特率分频、FIFO 和收发中断。 */
void uart3_init(uint32_t divisor) {
  fio_set_direction(FIO1, 0x20000000);
  fio_clear(FIO1, 0x20000000);
  SYSTEM_CONTROL->power_control = system_pconp | 0x2000000; /* PCONP UART3 上电 */
  PIN_SELECT->PINSEL[0] = PIN_SELECT->PINSEL[0] | 2;        /* PINSEL UART3 引脚 */
  PIN_SELECT->PINSEL[0] = PIN_SELECT->PINSEL[0] | 8;
  if (communication_frame_mode == '\0') {
    UART3->LCR = 0x87; /* LCR：8 位+DLAB */
  }
  if (communication_frame_mode == '\x01') {
    UART3->LCR = 0x8b;
  }
  if (communication_frame_mode == '\x02') {
    UART3->LCR = 0x9b;
  }
  if (communication_frame_mode == '\x03') {
    UART3->LCR = 0x83;
  }
  divisor = uart3_select_baud_divisor(divisor);
  uart3_write_baud_divisor(divisor);
  if (communication_frame_mode == '\0') {
    UART3->LCR = 7; /* LCR：8N1，清 DLAB */
  }
  if (communication_frame_mode == '\x01') {
    UART3->LCR = 0xb;
  }
  if (communication_frame_mode == '\x02') {
    UART3->LCR = 0x1b;
  }
  if (communication_frame_mode == '\x03') {
    UART3->LCR = 3;
  }
  UART3->FCR = 7; /* FCR：使能 FIFO+清 */
  NVIC_ISER0 = 0x100;
  UART3->IER = UART3->IER | 1; /* IER RBR 中断 */
  UART3->IER = UART3->IER | 2; /* IER THRE 中断 */
  return;
}

void uart3_tx_byte(uint8_t tx_byte) {
  fio_set(FIO1, 0x20000000);
  uart3_tx_state = 6;
  uart3_tx_index = 0;
  uart3_tx_length = tx_byte;
  do {
  } while ((UART3->LSR & 0x20) == 0); /* 等 THRE */
  UART3->THR = *uart3_tx_buffer_ptr;
  return;
}

void uart3_rx_timeout_monitor(void) {
  volatile uint32_t *rx_gap_cnt;
  volatile uint32_t *tick_cnt;
  volatile uint8_t *tx_tick;

  rx_gap_cnt = &uart3_rx_timeout;
  if ((communication_detection != '\0') &&
      (uart3_rx_timeout = uart3_rx_timeout + 1, 0x7530 < *rx_gap_cnt)) {
    uart3_rx_timeout = 0;
    output_fault_flags = output_fault_flags | FAULT_HARDWARE_RESET;
  }
  tick_cnt = &uart3_global_tick;
  uart3_global_tick = uart3_global_tick + 1;
  if (300 < *tick_cnt) {
    *tick_cnt = 0;
    uart3_init(0);
  }
  tx_tick = &uart3_tx_busy;
  if (uart3_tx_state == '\x01') {
    uart3_tx_busy = uart3_tx_busy + 1;
    if (10 < *tx_tick) {
      *tx_tick = 0;
      uart3_tx_state = '\x05';
      UART3->IER = UART3->IER & 0xfffffffe;
    }
  }
  return;
}

/* UART3 中断处理：接收字节入帧，发送缓冲区按 THRE 中断逐字节输出。 */
void UART3_IRQHandler(void) {
  volatile uint8_t *tx_index;
  uint32_t iir_cause;

  iir_cause = uart3_read_iir_word() & 0xe; /* IIR 中断原因 */
  if (iir_cause == 4) {
    uart3_receive_frame(); /* RX 组帧子例程（IIR 原因保持原值） */
  }
  tx_index = &uart3_tx_index;
  if (iir_cause == 2) {
    uart3_tx_index = uart3_tx_index + 1; /* 发送索引++ */
    if (*tx_index < uart3_tx_length) {   /* 未发完 */
      UART3->THR = *(volatile uint8_t *)(uart3_tx_buffer_ptr + (uint32_t)uart3_tx_index);
    } else { /* 发完 */
      fio_clear(FIO1, 0x20000000);
      uart3_tx_state = 0;
      UART3->IER = UART3->IER | 1;
    }
  }
  return;
}

/* 接收帧字节组装。 */
void uart3_receive_frame(void) {
  volatile uint8_t *receive_state = &uart3_rx_state;
  volatile uint8_t *inter_byte_gap = &uart3_rx_gap;
  volatile uint8_t *receive_index = &uart3_rx_index;
  volatile uint8_t *receive_buffer = uart3_rx_buffer;

  if (*receive_state == 0) {
    *receive_index = 0;
    *receive_state = 1;
  }
  if (*receive_state == 1) {
    *inter_byte_gap = 0;
    receive_buffer[*receive_index] = UART3->RBR;
    *receive_index = (uint8_t)(*receive_index + 1);
  }
}
