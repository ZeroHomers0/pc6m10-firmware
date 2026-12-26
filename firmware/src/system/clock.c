/* LPC1765 时钟与 PLL 系统初始化。 */

#include "memory/firmware_memory_map.h"
#include "bsp/lpc1765_regs.h"
#include "system/system.h"

/* ==================== 芯片时钟/电源初始化 ==================== */

/* 系统初始化：使能主晶振 → 启动 PLL0/PLL1 → 配置外设时钟树。
 * 时钟/电源寄存器通过 lpc1765_regs.h 的结构体访问。
 * 开头置 SCS=0x20（OSCEN）并等待 OSCSTAT(bit6) 表示主晶振起振；
 * 修改 PLLxCON 后需向 PLLxFEED 依次写 0xAA、0x55 锁存，并等待 PLLxSTAT 锁相完成。 */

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
