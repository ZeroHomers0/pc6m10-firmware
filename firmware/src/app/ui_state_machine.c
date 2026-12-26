/* 人机界面状态机：公共状态更新、主入口与页面分发。 */

#include "common/types.h"
#include "common/constants.h"
#include "memory/firmware_memory_map.h"
#include "system/system.h"
#include "bsp/gpio.h"
#include "drivers/lcd.h"
#include "drivers/i2c.h"
#include "app/input.h"
#include "app/parameters.h"
#include "app/ui_state_machine.h"
#include "app/ui_strings.h"
#include "app/output_stage.h"
#include "app/language.h"
#include "ui_pages_internal.h"

/* 密码校验反馈延时：外层 10000 次、内层 1000 次，每完成一次外层喂狗。 */
void ui_delay_for_password_feedback(void) {
  watchdog_delay_outer_ticks = 0;
  for (;;) {
    watchdog_delay_inner_ticks = 0;
    do {
      (watchdog_delay_inner_ticks)++;
    } while (watchdog_delay_inner_ticks < UI_WATCHDOG_DELAY_INNER_FAST_TICKS);
    watchdog_feed();
    (watchdog_delay_outer_ticks)++;
    if (watchdog_delay_outer_ticks >= UI_WATCHDOG_DELAY_OUTER_LONG_TICKS)
      break;
  }
}

/* 界面状态机主处理：先更新公共入口状态，再按当前页面编号分发事件。 */

/* 状态机公共入口：处理按键唤醒/背光超时、运行计时、故障事件码、统计同步与输入联锁检查。 */
static void ui_state_machine_update_entry(key_code_t key_code) {
  /* 公共入口逻辑 */
  (state_entry_ticks)++;
  if (key_code != KEY_NONE) {
    state_entry_ticks = 0;
    lcd_backlight_set(1);
  }

  if (state_entry_ticks > UI_BACKLIGHT_IDLE_TICKS) {
    state_entry_ticks = 0;
    lcd_backlight_set(0);
  }

  if (input_debounce_p09() == 1) { /* P0.9 高电平：累计/影子值→EEPROM */
    if (runtime_total_hour != eeprom_shadow_runtime_hours) {
      eeprom_shadow_runtime_hours = runtime_total_hour;
      i2c_write_reg((runtime_total_hour >> 8) & 0xff, EEPROM_REG_RUNTIME_HOURS);
      i2c_write_reg(runtime_total_hour & 0xff, EEPROM_REG_RUNTIME_HOURS + 1);
    }
    if (runtime_total_minute != eeprom_shadow_runtime_minutes) {
      eeprom_shadow_runtime_minutes = runtime_total_minute;
      i2c_write_reg((runtime_total_minute >> 8) & 0xff, EEPROM_REG_RUNTIME_MINUTES);
      i2c_write_reg(runtime_total_minute & 0xff, EEPROM_REG_RUNTIME_MINUTES + 1);
    }
    if (runtime_persist_counter != runtime_persisted_value) {
      runtime_persisted_value = runtime_persist_counter;
      i2c_write_reg((runtime_persisted_value >> 8) & 0xff, EEPROM_REG_RUNTIME_TOTAL);
      i2c_write_reg(runtime_persisted_value & 0xff, EEPROM_REG_RUNTIME_TOTAL + 1);
    }
    if (manual_reference_value != eeprom_shadow_edit_value) {
      eeprom_shadow_edit_value = manual_reference_value;
      i2c_write_reg((manual_reference_value >> 8) & 0xff, EEPROM_REG_EDIT_VALUE);
      i2c_write_reg(manual_reference_value & 0xff, EEPROM_REG_EDIT_VALUE + 1);
    }
  }

  if (output_fault_flags != 0) { /* 故障：置事件码 + 关输出 + 停机 */
    ui_event_code = 0;
    if (output_fault_flags & FAULT_PHASE_C_LOSS)
      ui_event_code = 1;
    if (output_fault_flags & FAULT_PHASE_B_LOSS)
      ui_event_code = 1;
    if (output_fault_flags & FAULT_PHASE_A_LOSS)
      ui_event_code = 1;
    if (output_fault_flags & FAULT_PHASE_IMBALANCE)
      ui_event_code = 2;
    if (output_fault_flags & FAULT_SEVERE_PHASE_IMBALANCE)
      ui_event_code = 3;
    if (output_fault_flags & FAULT_CURRENT_LIMIT)
      ui_event_code = 4;
    if (output_fault_flags & FAULT_OUTPUT_TIMEOUT)
      ui_event_code = 5;
    if (output_fault_flags & FAULT_OVERVOLTAGE)
      ui_event_code = 6;
    if (output_fault_flags & FAULT_UNDERVOLTAGE)
      ui_event_code = 7;
    if (output_fault_flags & FAULT_FEEDBACK_TIMEOUT)
      ui_event_code = 8;
    if (output_fault_flags & FAULT_EXTERNAL_INPUT)
      ui_event_code = 9;
    if (output_fault_flags & FAULT_EXTERNAL_RESET)
      ui_event_code = 0xa;
    if (output_fault_flags & FAULT_HARDWARE_RESET)
      ui_event_code = 0xb;
    if (output_fault_flags & FAULT_FEEDBACK_LOSS)
      ui_event_code = 0xc;
    if (output_fault_flags & FAULT_EMERGENCY_STOP)
      ui_event_code = 0xd;
    if (output_fault_flags & FAULT_STARTUP_TIMEOUT)
      ui_event_code = 0xe;
    bsp_gpio_p0_22_set(0);
    bsp_gpio_p1_22_set(0);
    bsp_gpio_p0_21_set(1);
    bsp_gpio_p1_23_set(1);
    run_stop_state = 0;
    stop_pending = 1;
    stop_request = 0;
    operation_configuration = 0;
    output_setpoint = 0;
    output_ramp_counter = 0;
    output_ramp_value = 0;
    output_ramp_target = 0;
    output_run_state = 0;
    board_outputs_set_safe();
  } else {
    bsp_gpio_p0_21_set(0);
    bsp_gpio_p1_23_set(0);
    ui_event_code = 0;
  }

  if (operation_configuration != 0) { /* 运行统计 */
    bsp_gpio_p0_22_set(1);
    bsp_gpio_p1_22_set(1);
    (runtime_tick)++;
    if (runtime_tick > 0x7530) {
      runtime_tick = 0;
      (runtime_current_minute)++;
      (runtime_total_minute)++;
      if (runtime_current_minute >= UI_MINUTES_PER_HOUR) {
        runtime_current_minute = 0;
        (runtime_current_hour)++;
      }
      if (runtime_total_minute >= UI_MINUTES_PER_HOUR) {
        runtime_total_minute = 0;
        (runtime_total_hour)++;
        (runtime_persist_counter)++;
      }
      if (runtime_persist_counter >= 0x140)
        runtime_persist_counter = 0;
    }
    if (runtime_persist_counter == 0x78 && parameter_sync_pending == 0) {
      parameter_sync_pending = 1;
      parameter_sync_retry_count = 0;
      parameters_sync_to_eeprom();
    }

    if (runtime_persist_counter == 0x12c && parameter_sync_pending == 2 &&
        parameter_sync_retry_count == 0) {
      parameter_sync_pending = 0;
      parameter_sync_retry_count = 1;
      parameters_sync_to_eeprom();
    }
  }

  if (parameter_sync_state != 1) {
    bsp_gpio_p0_20_set(1);
    bsp_gpio_p0_21_set(1);
    bsp_gpio_p0_22_set(1);
  }

  run_stop_debounce_result = input_debounce_p116();
  if (output_fault_flags == 0 && run_stop_debounce_result == 2)
    output_fault_flags |= FAULT_EXTERNAL_RESET;

  (phase_loss_check_interval)++;
  if (phase_loss_check_interval > 0x64) {
    phase_loss_check_interval = 0;
    if (output_eint1_flag == 0 && parameter_phase_loss_enable > 0) {
      (phase_loss_counter_a)++;
      if (phase_loss_counter_a == 5) {
        phase_loss_counter_a = 0;
        output_fault_flags |= FAULT_PHASE_A_LOSS;
      }
    } else {
      phase_loss_counter_a = 0;
      output_fault_flags &= ~FAULT_PHASE_A_LOSS;
    }
    if (output_eint2_flag == 0 && parameter_phase_loss_enable > 0) {
      (phase_loss_counter_b)++;
      if (phase_loss_counter_b == 5) {
        phase_loss_counter_b = 0;
        output_fault_flags |= FAULT_PHASE_B_LOSS;
      }
    } else {
      phase_loss_counter_b = 0;
      output_fault_flags &= ~FAULT_PHASE_B_LOSS;
    }
    if (output_eint3_flag == 0 && parameter_phase_loss_enable > 0) {
      (phase_loss_counter_c)++;
      if (phase_loss_counter_c == 5) {
        phase_loss_counter_c = 0;
        output_fault_flags |= FAULT_PHASE_C_LOSS;
      }
    } else {
      phase_loss_counter_c = 0;
      output_fault_flags &= ~FAULT_PHASE_C_LOSS;
    }
    output_eint1_flag = 0;
    output_eint2_flag = 0;
    output_eint3_flag = 0;
  }
}

static void ui_state_machine_dispatch_pages(key_code_t key_code);

/* 界面状态机主入口：更新公共状态后按当前页面编号分发事件。 */
void ui_state_machine_process(key_code_t key_code) {
  ui_state_machine_update_entry(key_code);
  ui_state_machine_dispatch_pages(key_code);
}

/* 根据当前页面编号分发到对应页面处理函数。 */
static void ui_state_machine_dispatch_pages(key_code_t key_code) {
  switch (ui_screen_id) {
  case UI_SCREEN_MAIN_MENU:
    ui_page_main(key_code);
    return;
  case UI_SCREEN_CALIBRATION_MENU:
    ui_page_calibration_menu(key_code);
    return;
  case UI_SCREEN_CALIBRATION_ACTIVE:
    ui_page_calibration_active(key_code);
    return;
  case UI_SCREEN_CALIBRATION_RESULT:
    ui_page_calibration_result(key_code);
    return;
  case UI_SCREEN_BASIC_PARAMETERS:
    ui_page_basic_parameters(key_code);
    return;
  case UI_SCREEN_BASIC_PARAMETER_EDIT:
    ui_page_basic_parameter_edit(key_code);
    return;
  case UI_SCREEN_PROTECTION_PARAMETERS:
    ui_page_protection(key_code);
    return;
  case UI_SCREEN_COMMUNICATION_PARAMETERS:
    ui_page_communication(key_code);
    return;
  case UI_SCREEN_PHASE_CALIBRATION:
    ui_page_phase_calibration(key_code);
    return;
  case UI_SCREEN_RUNTIME_QUERY:
    ui_page_runtime_query(key_code);
    return;
  case UI_SCREEN_VERSION:
    ui_page_version(key_code);
    return;
  case UI_SCREEN_MANUAL_BALANCE:
    ui_page_manual_balance(key_code);
    return;
  case UI_SCREEN_RUNTIME_CLEAR:
    ui_page_runtime_clear(key_code);
    return;
  case UI_SCREEN_STATUS_MONITOR:
    ui_page_status_monitor(key_code);
    return;
  case UI_SCREEN_RUNTIME_HOURS:
    ui_page_runtime_hours(key_code);
    return;
  case UI_SCREEN_PID_PARAMETERS:
    ui_page_pid(key_code);
    return;
  case UI_SCREEN_AUTHENTICATION:
    ui_page_authentication(key_code);
    return;
  case UI_SCREEN_LANGUAGE:
    ui_page_language(key_code);
    return;
  default:

    (ui_idle_timeout_ticks)++;
    if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
      ui_idle_timeout_ticks = 0;
      ui_screen_id = UI_SCREEN_MAIN_MENU;
      display_show_main_screen();
    }
    return;
  }
}
