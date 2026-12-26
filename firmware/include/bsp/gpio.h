/* 板级 GPIO 输入输出与片上外设引脚控制接口。 */
#ifndef FIRMWARE_BSP_GPIO_H
#define FIRMWARE_BSP_GPIO_H

#include <stdint.h>
#include "common/types.h"

void board_pins_configure(void);
void lcd_gpio_init(void);
void gpio2_init(void);
void input_gpio_init(void);
void input_gpio0_init(void);
uint32_t input_read_p02(void);
void board_outputs_set_safe(void);
void bsp_gpio_p0_22_set(int level);
void bsp_gpio_p1_22_set(int level);
void bsp_gpio_p1_20_set(int level);
void bsp_gpio_p1_21_set(int level);
void bsp_gpio_p1_23_set(int level);
void bsp_gpio_p0_20_set(int level);
void bsp_gpio_p0_21_set(int level);

#endif /* FIRMWARE_BSP_GPIO_H */
