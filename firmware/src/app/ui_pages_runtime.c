/* 人机界面页面：运行时间、状态监视、版本与手动平衡。 */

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

/* 运行时间查询页面处理。 */
void ui_page_runtime_query(key_code_t key_code) {
  if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 6;
    parameters_sync_to_eeprom();
    display_clear();
    display_draw_string(UI_STR_BASIC_LABEL_05, 0, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_06, 1, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_07, 2, 0, 1);
    display_draw_string(UI_STR_BASIC_LABEL_08, 3, 0, 0);
    return;
  }
  /* key_code == KEY_CLEAR_STATISTICS 统计清零 → 4 个时间 word 归零并重显 */
  if (key_code == KEY_CLEAR_STATISTICS) {
    runtime_current_hour = 0;
    runtime_current_minute = 0;
    runtime_total_hour = 0;
    runtime_total_minute = 0;
    display_draw_uint5(runtime_current_hour, 1, 3, 0);
    display_draw_uint2(runtime_current_minute, 1, 0xa, 0);
    display_draw_uint5(runtime_total_hour, 3, 3, 0);
    display_draw_uint2(runtime_total_minute, 3, 0xa, 0);
  }
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

/* 版本信息页面处理。 */
void ui_page_version(key_code_t key_code) {
  if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 7;
    parameters_sync_to_eeprom();
    display_clear();
    display_draw_string(UI_STR_BASIC_LABEL_05, 0, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_06, 1, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_07, 2, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_08, 3, 0, 1);
    return;
  }
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_LONG_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

/* 手动平衡页面处理。 */
void ui_page_manual_balance(key_code_t key_code) {
  output_enable_state_byte = 1;
  /* phase_balance_angle 增/ 减 */
  if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
    ui_idle_timeout_ticks = 0;
    (phase_balance_angle)++;
    if (phase_balance_angle > 0xc7)
      phase_balance_angle = 0xc7;
    display_draw_signed_angle(phase_balance_angle, 2, 7, 1);
  }
  if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
    ui_idle_timeout_ticks = 0;
    if (phase_balance_angle < 2)
      phase_balance_angle = 2;
    (phase_balance_angle)--;
    display_draw_signed_angle(phase_balance_angle, 2, 7, 1);
  }
  /* 运行状态行显示（逻辑同相位校准页）。 */
  if (output_fault_flags != 0) {
    display_draw_string(UI_STR_STATUS_FAULT, 3, 0xa, 0);
  } else {
    if (operation_configuration == 0 && ui_system_status != 1) {
      ui_system_status = 1;
      display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
    }
    if (operation_configuration == 1 && ui_system_status != 2) {
      ui_system_status = 2;
      display_draw_string(UI_STR_STATUS_OUTPUT_DISABLED, 3, 0xa, 0);
    }
  }
  if (key_code == KEY_START) {
    operation_configuration = 1;
    ui_idle_timeout_ticks = 0;
  }
  if (key_code == KEY_STOP) {
    operation_configuration = 0;
    ui_idle_timeout_ticks = 0;
  }
  output_run_stop_preset();
  if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 8;
    display_clear();
    display_draw_string(UI_STR_MANUAL_BALANCE_PAGE_TITLE, 0, 0, 1);
    display_draw_string(UI_STR_MANUAL_BALANCE_PAGE_LABEL, 1, 0, 0);
    display_draw_string(UI_STR_MANUAL_BALANCE_PAGE_LABEL, 2, 0, 0);
    display_draw_string(UI_STR_MANUAL_BALANCE_PAGE_LABEL, 3, 0, 0);
    if (phase_balance_angle != eeprom_shadow_phase_calib) { /* 写回 EEPROM 参数同步。 */
      eeprom_shadow_phase_calib = phase_balance_angle;
      i2c_write_reg(eeprom_shadow_phase_calib, EEPROM_REG_PHASE_CALIB);
    }
    operation_configuration = 0;
    output_run_stop_preset();
    output_enable_state_byte = 0;
    return;
  }
  /* 超时尾 */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_LONG_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    operation_configuration = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    output_enable_state_byte = 0;
  }
  return;
}

/* 运行时间清零确认页面处理。 */
void ui_page_runtime_clear(key_code_t key_code) {
  if (key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  if (key_code == KEY_CLEAR_STATISTICS) {
    runtime_current_hour = 0;
    runtime_current_minute = 0;
    runtime_total_hour = 0;
    runtime_total_minute = 0;
    display_draw_uint5(runtime_current_hour, 1, 3, 0);
    display_draw_uint2(runtime_current_minute, 1, 0xa, 0);
    display_draw_uint5(runtime_total_hour, 3, 3, 0);
    display_draw_uint2(runtime_total_minute, 3, 0xa, 0);
  }
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

/* 状态监视/故障代码页面处理。 */
void ui_page_status_monitor(key_code_t key_code) {
  if (key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  /* 每 UI_STATUS_REFRESH_TICKS 次刷新状态行（标题 + 各故障位对应状态串） */
  (ui_statistics_timeout_ticks)++;
  if (ui_statistics_timeout_ticks > UI_STATUS_REFRESH_TICKS) {
    ui_statistics_timeout_ticks = 0;
    display_draw_string(UI_STR_STATUS_MONITOR_TITLE, 0, 4, 0);
    if (output_fault_flags == 0) {
      display_draw_string(UI_STR_STATUS_MONITOR_LABEL, 2, 0, 0);

      return;
    } else {
      if (output_fault_flags & FAULT_PHASE_C_LOSS)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_1, 2, 0, 0);
      if (output_fault_flags & FAULT_PHASE_B_LOSS)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_1, 2, 0, 0);
      if (output_fault_flags & FAULT_PHASE_A_LOSS)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_1, 2, 0, 0);
      if (output_fault_flags & FAULT_PHASE_IMBALANCE)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_2, 2, 0, 0);
      if (output_fault_flags & FAULT_OVERVOLTAGE)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_3, 2, 0, 0);
      if (output_fault_flags & FAULT_UNDERVOLTAGE)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_4, 2, 0, 0);
      if (output_fault_flags & FAULT_CURRENT_LIMIT)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_5, 2, 0, 0);
      if (output_fault_flags & FAULT_EXTERNAL_INPUT)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_6, 2, 0, 0);
      if (output_fault_flags & FAULT_FEEDBACK_TIMEOUT)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_7, 2, 0, 0);
      if (output_fault_flags & FAULT_SEVERE_PHASE_IMBALANCE)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_8, 2, 0, 0);
      if (output_fault_flags & FAULT_OUTPUT_TIMEOUT)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_9, 2, 0, 0);
      if (output_fault_flags & FAULT_FEEDBACK_LOSS)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_10, 2, 0, 0);
      if (output_fault_flags & FAULT_STARTUP_TIMEOUT)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_11, 2, 0, 0);
      if (output_fault_flags & FAULT_EXTERNAL_RESET)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_12, 2, 0, 0);
      if (output_fault_flags & FAULT_HARDWARE_RESET)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_13, 2, 0, 0);
      if (output_fault_flags & FAULT_EMERGENCY_STOP)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_14, 2, 0, 0);
    }
  }
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

/* 运行小时数页面处理。 */
void ui_page_runtime_hours(key_code_t key_code) {
  if (key_code == KEY_CONFIRM) {

    ui_item_index = 0;
    while (ui_item_index < 6) {
      if (password_input_buffer_ptr[ui_item_index] == password_part_b_ptr[ui_item_index]) {
        password_input_buffer_ptr[ui_item_index] = 0;
        (ui_item_index)++;
      } else {
        /* 密码错误：显示密码错误提示并延时后返回主菜单。 */
        display_clear();
        display_draw_string(UI_STR_PASSWORD_ERROR, 1, 4, 0);
        ui_delay_for_password_feedback();
        ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
        ui_item_index = 3;
        display_clear();
        display_draw_string(UI_STR_STATIC_PAGE_TITLE, 0, 0, 0);
        display_draw_string(UI_STR_STATIC_PAGE_LINE_2, 1, 0, 0);
        display_draw_string(UI_STR_STATIC_PAGE_LINE_3, 2, 0, 0);
        display_draw_string(UI_STR_STATIC_PAGE_LINE_4, 3, 0, 1);
        return;
      }
    }
    /* 写回 EEPROM 参数同步。 */
    display_clear();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_1, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_2, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_3, 1, 0, 0);
    ui_delay_for_password_feedback();
    ui_language_save(UI_LANGUAGE_CHINESE);
    i2c_write_reg(0, EEPROM_REG_BANK_A_MAGIC_FIRST);
    i2c_write_reg(0, EEPROM_REG_BANK_A_MAGIC_SECOND);
    for (;;) {
    } /* 死等（系统重置进入初始参数） */
  } else if (key_code == KEY_INITIAL_PARAMETER_PASSWORD) {

    ui_item_index = 0;
    while (ui_item_index < 6) {
      if (password_input_buffer_ptr[ui_item_index] == password_part_c_ptr[ui_item_index]) {
        password_input_buffer_ptr[ui_item_index] = 0;
        (ui_item_index)++;
      } else {
        display_clear();
        display_draw_string(UI_STR_PASSWORD_ERROR, 1, 4, 0);
        ui_delay_for_password_feedback();
        ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
        ui_item_index = 3;
        display_clear();
        display_draw_string(UI_STR_STATIC_PAGE_TITLE, 0, 0, 0);
        display_draw_string(UI_STR_STATIC_PAGE_LINE_2, 1, 0, 0);
        display_draw_string(UI_STR_STATIC_PAGE_LINE_3, 2, 0, 0);
        display_draw_string(UI_STR_STATIC_PAGE_LINE_4, 3, 0, 1);
        return;
      }
    }
    /* 写回 EEPROM 参数同步。 */
    display_clear();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_4, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_2, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_3, 1, 0, 0);
    ui_delay_for_password_feedback();
    ui_language_save(UI_LANGUAGE_CHINESE);
    i2c_write_reg(0, EEPROM_REG_BANK_A_MAGIC_FIRST);
    i2c_write_reg(0, EEPROM_REG_BANK_A_MAGIC_SECOND);
    i2c_write_reg(0, EEPROM_REG_BANK_B_MAGIC_FIRST);
    i2c_write_reg(0, EEPROM_REG_BANK_B_MAGIC_SECOND);
    for (;;) {
    }
  } else if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 3;
    parameters_sync_to_eeprom();
    display_clear();
    display_draw_string(UI_STR_STATIC_PAGE_TITLE, 0, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_2, 1, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_3, 2, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_4, 3, 0, 1);
    return;
  } else if (key_code != KEY_NONE) {
    /* 密码数字输入（key_code==其它正值都当数字）——key_code<=0 走超时尾 */
    if (ui_item_index < 6) {
      password_input_buffer_ptr[ui_item_index] = key_code;
      display_draw_char8(0x2a, 1, (uint8_t)(ui_item_index + 7), 0);
      (ui_item_index)++;
    }
    return;
  }
  /* 超时尾 */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}
