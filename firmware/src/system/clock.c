/* LPC1765 时钟与 PLL 系统初始化。 */

#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "system/system.h"

/* ==================== 芯片时钟/电源初始化 ==================== */

/* 系统初始化：使能主晶振 → PLL0/PLL1 → 外设时钟树
 * 时钟/电源寄存器块 0x400FC000（SCB 区，对照语义地址映射）：
 * 所有 PLL、PCLK 和 PCONP 寄存器均通过 firmware_memory_map.h 的语义化地址访问。
 * 开头 SCS=0x20（OSCEN）并轮询 OSCSTAT(bit6) 等主晶振起振（原固件）。
 * PLL 配置要点：改 PLLxCON 后须向 PLLxFEED 写 0xAA→0x55 序列锁存；随后
 * do{}while 轮询 PLLxSTAT 位直到锁相完成。pll_feed 即 PLL0FEED 寄存器指针。 */

void SystemInit(void) {
  CLOCK_CONTROL->SYSTEM_CONTROL_AND_STATUS = 0x20;
  do {
  } while ((CLOCK_CONTROL->SYSTEM_CONTROL_AND_STATUS & 0x40) == 0);
  CLOCK_CONTROL->CLOCK_CONFIGURATION = 3;
  CLOCK_CONTROL->CLOCK_SOURCE_SELECT = 1;
  CLOCK_CONTROL->PLL0_CONFIG = system_pll0_config_value;
  CLOCK_CONTROL->PLL0_FEED = 0xaa;
  CLOCK_CONTROL->PLL0_FEED = 0x55;
  CLOCK_CONTROL->PLL0_CONTROL = 1;
  CLOCK_CONTROL->PLL0_FEED = 0xaa;
  CLOCK_CONTROL->PLL0_FEED = 0x55;
  do {
  } while ((CLOCK_CONTROL->PLL0_STATUS & 0x4000000) == 0);
  CLOCK_CONTROL->PLL0_CONTROL = 3;
  CLOCK_CONTROL->PLL0_FEED = 0xaa;
  CLOCK_CONTROL->PLL0_FEED = 0x55;
  do {
  } while ((CLOCK_CONTROL->PLL0_STATUS & 0x3000000) == 0);
  CLOCK_CONTROL->PLL1_CONFIG = 0x23;
  CLOCK_CONTROL->PLL1_FEED = 0xaa;
  CLOCK_CONTROL->PLL1_FEED = 0x55;
  CLOCK_CONTROL->PLL1_CONTROL = 1;
  CLOCK_CONTROL->PLL1_FEED = 0xaa;
  CLOCK_CONTROL->PLL1_FEED = 0x55;
  do {
  } while ((CLOCK_CONTROL->PLL1_STATUS & 0x400) == 0);
  CLOCK_CONTROL->PLL1_CONTROL = 3;
  CLOCK_CONTROL->PLL1_FEED = 0xaa;
  CLOCK_CONTROL->PLL1_FEED = 0x55;
  do {
  } while ((CLOCK_CONTROL->PLL1_STATUS & 0x300) == 0);
  CLOCK_CONTROL->PERIPHERAL_CLOCK_SELECT0 = 0;
  CLOCK_CONTROL->PERIPHERAL_CLOCK_SELECT1 = 0;
  SYSTEM_CONTROL->power_control = system_pconp_default;
  CLOCK_CONTROL->CLOCK_OUTPUT_CONFIG = 0;
  CLOCK_CONTROL->SYSTEM_CONTROL_REGISTER = 0x303a;
  return;
}
