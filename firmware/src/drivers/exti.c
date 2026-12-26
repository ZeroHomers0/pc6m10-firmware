/* EINT1/EINT2/EINT3 外部中断初始化。 */

#include "bsp/lpc1765_regs.h"
#include "bsp/nvic.h"
#include "drivers/exti.h"

/* EINT1 外部中断初始化（P2.11，边沿触发，清挂起，NVIC 0x13=19）
 * 局部：base = 先 PINSEL(0x4002C000,+0x10 PINSEL4) 后 SCB(0x400FC000,EXTINT/EXTMODE/EXTPOLAR)
 * 复用基址 */

void eint1_init(void) {
  SYSTEM_CONTROL->external_interrupt = SYSTEM_CONTROL->external_interrupt | 2; /* EXTINT 清 EINT1 */
  PIN_SELECT->PINSEL[4] = PIN_SELECT->PINSEL[4] | 0x400000;                    /* P2.11=EINT1 */
  PIN_SELECT->PINSEL[4] = PIN_SELECT->PINSEL[4] & 0xff7fffff;
  SYSTEM_CONTROL->external_mode = SYSTEM_CONTROL->external_mode | 2; /* EXTMODE 边沿 */
  SYSTEM_CONTROL->external_polarity = SYSTEM_CONTROL->external_polarity & 0xfffffffd; /* 下降沿 */
  SYSTEM_CONTROL->external_interrupt = SYSTEM_CONTROL->external_interrupt | 2; /* 清挂起 */
  nvic_enable_irq(0x13); /* NVIC EINT1_IRQ=19 */
  return;
}

/* EINT2 外部中断初始化（P2.12，边沿触发，NVIC 0x14=20）
 * 局部：base = 先 PINSEL(0x4002C000) 后 SCB(0x400FC000) 复用基址 */
void eint2_init(void) {
  PIN_SELECT->PINSEL[4] = PIN_SELECT->PINSEL[4] | 0x1000000; /* P2.12=EINT2 */
  PIN_SELECT->PINSEL[4] = PIN_SELECT->PINSEL[4] & 0xfdffffff;
  SYSTEM_CONTROL->external_mode = SYSTEM_CONTROL->external_mode | 4; /* EXTMODE 边沿 */
  SYSTEM_CONTROL->external_polarity = SYSTEM_CONTROL->external_polarity & 0xfffffffb; /* 下降沿 */
  nvic_enable_irq(0x14); /* NVIC EINT2_IRQ=20 */
  return;
}

/* EINT3 外部中断初始化（P2.13，边沿触发，NVIC 0x15=21）
 * 局部：base = 先 PINSEL(0x4002C000) 后 SCB(0x400FC000) 复用基址 */
void eint3_init(void) {
  PIN_SELECT->PINSEL[4] = PIN_SELECT->PINSEL[4] | 0x4000000; /* P2.13=EINT3 */
  PIN_SELECT->PINSEL[4] = PIN_SELECT->PINSEL[4] & 0xf7ffffff;
  SYSTEM_CONTROL->external_mode = SYSTEM_CONTROL->external_mode | 8; /* EXTMODE 边沿 */
  SYSTEM_CONTROL->external_polarity = SYSTEM_CONTROL->external_polarity & 0xfffffff7; /* 下降沿 */
  nvic_enable_irq(0x15); /* NVIC EINT3_IRQ=21 */
  return;
}
