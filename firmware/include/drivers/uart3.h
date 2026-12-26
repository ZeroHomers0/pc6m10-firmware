/* UART3 与 Modbus RTU 字节收发接口。 */
#ifndef FIRMWARE_DRIVERS_UART3_H
#define FIRMWARE_DRIVERS_UART3_H

#include <stdint.h>

void uart3_init(uint32_t divisor);
void uart3_tx_byte(uint8_t tx_byte);
void uart3_rx_timeout_monitor(void);
void UART3_IRQHandler(void);
void uart3_receive_frame(void);

#endif /* FIRMWARE_DRIVERS_UART3_H */
