/* TIMER1/TIMER2 外设初始化。 */

#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "bsp/nvic.h"
#include "drivers/timer.h"

/* TIMER1 初始化（IRQ2）：复位计数、设置预分频 PR=0x18、匹配值 MR0=999，
 * 并使能匹配中断与自动复位（MCR=3）。TIMER1 用于 LCD 动态扫描与触发时序。 */

void timer1_init(void) {
  TIMER1->TCR = 2;    /* TCR=2：TC 复位 */
  TIMER1->PR = 0x18;  /* PR=0x18：预分频 */
  TIMER1->MR0 = 999;  /* MR0=999 匹配值 */
  TIMER1->IR = 0xff;  /* IR 清中断 */
  TIMER1->MCR = 3;    /* MCR=3：MR0 匹配中断+复位 */
  nvic_enable_irq(2); /* NVIC TIMER1_IRQ */
  return;
}

/* TIMER2 初始化（IRQ3）：打开 PCONP 时钟、复位计数、设置预分频 PR=0x18、
 * 匹配值 MR0=999，并使能匹配中断与自动复位（MCR=3）。 */
void timer2_init(void) {
  SYSTEM_CONTROL->power_control = system_pconp | 0x400000; /* PCONP bit22 TMR2 */
  TIMER2->TCR = 2;                                         /* TCR=2：TC 复位 */
  TIMER2->PR = 0x18;                                       /* PR=0x18：预分频 */
  TIMER2->MR0 = 999;                                       /* MR0=999 匹配值 */
  TIMER2->IR = 0xff;                                       /* IR 清中断 */
  TIMER2->MCR = 3;                                         /* MCR=3：MR0 匹配中断+复位 */
  nvic_enable_irq(3);                                      /* 使能 TIMER2_IRQ */
  return;
}
