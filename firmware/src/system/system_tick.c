/* TIMER0 系统节拍初始化与节拍中断。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "system/system.h"

/* ==================== 系统节拍定时器 TIMER0 ==================== */

/* TIMER0 初始化：MR0=1999（节拍周期），匹配中断 IRQ1 */

void timer0_init(void) {
  SYSTEM_CONTROL->power_control = system_pconp | 2; /* PCONP |= 2：TIMER0 上电 */
  TIMER0->TCR = 2;                                  /* 复位 TC/PC（先复位再配置） */
  TIMER0->PR = 0x18;                                /* 预分频 24 */
  TIMER0->MR0 = 1999;                               /* MR0 = 1999（节拍周期） */
  TIMER0->IR = 0xff;                                /* 清全部中断标志 */
  TIMER0->MCR = 3;                                  /* MR0 匹配→中断 + 复位 */
  TIMER0->TCR = 1;                                  /* 计数使能 */
  NVIC_ISER0 = 2;                                   /* 使能 TIMER0 IRQ（IRQ1） */
  return;
}

/* TIMER0 节拍 ISR（主循环节拍源）：
 * tick_ready=1（主循环等待它）；phase_cnt++（钳位 200）；tick_countdown--（若非0） */
void TIMER0_IRQHandler(void) {
  volatile uint8_t *phase_counter_ptr;

  TIMER0->IR = 0xff;
  system_tick_ready = 1;
  phase_counter_ptr = &system_phase_counter;
  system_phase_counter = system_phase_counter + '\x01';
  if (200 < (uint8_t)*phase_counter_ptr) {
    *phase_counter_ptr = 200;
  }
  if (system_tick_countdown != '\0') {
    system_tick_countdown = system_tick_countdown + -1;
  }
  return;
}
