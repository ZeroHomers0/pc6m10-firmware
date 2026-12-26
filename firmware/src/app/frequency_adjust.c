/* 联锁页频率微调与 EEPROM 同步。 */

#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "drivers/lcd.h"
#include "drivers/i2c.h"
#include "app/input.h"
#include "app/ui_strings.h"
#include "app/frequency_adjust.h"
#include "app/parameters.h"

/* 联锁页面频率微调：处理按键增减、上下限钳位、EEPROM 同步和启停标志。 */
void frequency_adjust_process(key_code_t key_code) {
  volatile uint32_t *frequency_value = &frequency_adjust_value;
  int debounce_event;

  debounce_event = input_debounce_p09();
  if ((debounce_event == 1) && (frequency_adjust_value != frequency_adjust_shadow)) {
    frequency_adjust_shadow = frequency_adjust_value;
    i2c_write_reg((uint16_t)frequency_adjust_shadow >> 8, EEPROM_REG_FREQUENCY_ADJUST);
    i2c_write_reg((uint8_t)frequency_adjust_shadow, EEPROM_REG_FREQUENCY_ADJUST + 1);
  }
  if ((key_code == KEY_DOWN) || (key_code == KEY_FAST_UP)) {
    frequency_adjust_value = frequency_adjust_value + 1;
    if (0x2b0 < *frequency_value) {
      *frequency_value = 0x2b0;
    }
    display_draw_offset(frequency_adjust_value, 2, 7, 1);
  }
  if ((key_code == KEY_UP) || (key_code == KEY_FAST_DOWN)) {
    if (frequency_adjust_value < 0x45) {
      frequency_adjust_value = 0x45;
    }
    frequency_adjust_value = frequency_adjust_value - 1;
    display_draw_offset(frequency_adjust_value, 2, 7, 1);
  }
  if (key_code == KEY_START) {
    parameter_output_mode = 1;
    display_draw_string(UI_STR_STATUS_OUTPUT_DISABLED, 3, 0xb, 0);
  }
  if (key_code == KEY_STOP) {
    parameter_output_mode = 0;
    display_draw_string(UI_STR_FREQUENCY_STOPPED, 3, 0xb, 0);
  }
}
