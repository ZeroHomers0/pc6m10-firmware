/* 固件入口、启动初始化序列与主循环。 */

#include <stdbool.h>
#include "common/types.h"
#include "memory/firmware_memory_map.h"
#include "system/system.h"
#include "bsp/gpio.h"
#include "drivers/lcd.h"
#include "drivers/i2c.h"
#include "drivers/adc.h"
#include "drivers/uart3.h"
#include "drivers/timer.h"
#include "drivers/exti.h"
#include "protocol/modbus.h"
#include "app/input.h"
#include "app/parameters.h"
#include "app/ui_state_machine.h"
#include "app/ui_strings.h"
#include "app/output_stage.h"
#include "app/auth.h"
#include "app/frequency_adjust.h"
#include "app/language.h"

/* 主循环每拍调用前的保留钩子，当前为空操作。 */

static void startup_idle_hook(void) {
  return;
}

/* 系统入口。初始化顺序：
 * SystemInit → board_pins_configure → lcd_gpio_init → delay_startup_settle →
 * input_gpio0_init → input_read_p02 → timer0_init → input_gpio_init → i2c_gpio_init →
 * adc_init → parameters_load_config → ui_language_load → board_pins_configure →
 * gpio2_init → timer1_init/timer2_init → eint1/2/3_init → uart3_init →
 * delay_startup_settle → 认证流程 → display_show_main_screen → auth_retry →
 * watchdog_init(200) → 主循环。
 * 认证永久放行属于已授权定制：system_access_granted 置 1 后进入主循环；
 * 安全联锁输入有效时显示联锁提示并循环执行频率调节/停机预设。 */
void main(void) {
  volatile uint8_t *input_code_ptr;
  uint8_t input_key;
  int interlock_state;

  SystemInit();
  board_pins_configure();
  lcd_gpio_init();
  delay_startup_settle();
  input_gpio0_init();
  input_read_p02();
  timer0_init();
  input_gpio_init();
  i2c_gpio_init();
  adc_init();
  parameters_load_config();
  ui_language_load();
  board_pins_configure();
  gpio2_init();
  timer1_init();
  timer2_init();
  eint1_init();
  eint2_init();
  eint3_init();
  /* 默认分频参数使用 eint3_init 返回后的 r0=0x15，仅在波特率索引非法时作为 fallback。 */
  uart3_init(0x15);
  delay_startup_settle();
  if ((system_auth_enabled == '\0') && (system_auth_retry_count < 3)) {
    auth_challenge();
    if (system_auth_result == '\x01') {
      system_access_granted = 0;
    }
    if (system_auth_result == '\0') {
      system_access_granted = 1;
    }
    system_auth_retry_count = system_auth_retry_count + 1;
    parameters_sync_to_eeprom();
  }
  display_show_main_screen();
  auth_retry();
  watchdog_init(200);
  /* 认证永久放行（授权定制）：忽略挑战/重试结果，1=放行。 */
  system_access_granted = 1;
  if (system_access_granted == 0) {
    /* —— 认证失败：锁机屏（认证已永久放行，正常不可达） —— */
    display_clear();
    display_draw_string(UI_STR_AUTH_LOCK_LINE_1, 0, 4, 0);
    display_draw_string(UI_STR_AUTH_LOCK_LINE_2, 2, 4, 0);
    do {
      watchdog_feed();
    } while (true);
  }
  /* —— 认证通过 —— */
  interlock_state = input_check_interlock();
  if (interlock_state < 1) {
    /* —— 主循环（正常运行态）—— */
    do {
      do {
      } while (system_tick_ready != '\x01'); /* 等系统节拍就绪 */
      system_tick_ready = '\0';
      startup_idle_hook();
      adc0_scan_channels();
      input_key = input_scan();
      system_input_code = input_key;
      adc0_scan_channels();
      ui_state_machine_process(system_input_code);
      output_stage();
      watchdog_feed();
      uart3_rx_timeout_monitor();
      modbus_process_frame(0);
    } while (true);
  }
  /* —— 安全联锁触发（P0.2/P0.3）：显示联锁错误屏 + 降频 + 停机预设 —— */
  display_clear();
  display_draw_string(UI_STR_INTERLOCK_TITLE, 0, 4, 0);
  display_draw_string(UI_STR_INTERLOCK_LINE_2, 1, 2, 0);
  display_draw_string(UI_STR_INTERLOCK_LINE_3, 2, 2, 0);
  display_draw_offset(system_display_offset, 2, 7, 1);
  display_draw_string(UI_STR_INTERLOCK_LINE_4, 3, 0, 0);
  do {
    do {
    } while (system_tick_ready != '\x01');
    system_tick_ready = '\0';
    input_key = input_scan();
    input_code_ptr = &system_input_code;
    system_input_code = input_key;
    frequency_adjust_process(*input_code_ptr);
    output_run_stop_preset();
    watchdog_feed();
  } while (true);
}
