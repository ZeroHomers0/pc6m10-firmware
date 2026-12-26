/* TIMER1/TIMER2 外设初始化。 */

#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "bsp/nvic.h"
#include "drivers/timer.h"

/* TIMER1 初始化（IRQ2）：TCR 复位、PR=0x18 预分频、MR0=999、
 * 匹配中断+复位（MCR=3）。元素索引×4 = 寄存器字节偏移（TIMER 寄存器 4 字节对齐，
 * 与原厂 0xE816 反汇编逐地址一致）：[0]=IR、[1]=TCR、[2]=TC、[3]=PR、[5]=MCR、[6]=MR0。
 * 局部：timer1 = output_timer1_registers → 指向 TIMER1（0x40008000） */

void timer1_init(void) {
  TIMER1->TCR = 2;    /* TCR=2：TC 复位 */
  TIMER1->PR = 0x18;  /* PR=0x18：预分频 */
  TIMER1->MR0 = 999;  /* MR0=999 匹配值 */
  TIMER1->IR = 0xff;  /* IR 清中断 */
  TIMER1->MCR = 3;    /* MCR=3：MR0 匹配中断+复位 */
  nvic_enable_irq(2); /* NVIC TIMER1_IRQ */
  return;
}

/* TIMER2 初始化（IRQ3）：PCONP TMR2、TCR 复位、PR=0x18 预分频、
 * MR0=999、匹配中断+复位（MCR=3）。元素索引×4 = 寄存器字节偏移（TIMER 寄存器
 * 4 字节对齐，与原厂 0xE838 反汇编逐地址一致）。
 * 局部：timer2 = output_timer2_registers → 指向 TIMER2（0x40090000） */
void timer2_init(void) {
  SYSTEM_CONTROL->power_control = system_pconp | 0x400000; /* PCONP bit22 TMR2 */
  TIMER2->TCR = 2;                                         /* TCR=2：TC 复位 */
  TIMER2->PR = 0x18;                                       /* PR=0x18：预分频 */
  TIMER2->MR0 = 999;                                       /* MR0=999 匹配值 */
  TIMER2->IR = 0xff;                                       /* IR 清中断 */
  TIMER2->MCR = 3;                                         /* MCR=3：MR0 匹配中断+复位 */
  nvic_enable_irq(3); /* NVIC TIMER2_IRQ（反汇编 0xE868 核 r0=3） */
  return;
}
