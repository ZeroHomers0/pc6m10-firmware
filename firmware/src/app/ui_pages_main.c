/* 人机界面页面：主界面与校准流程。 */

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

/* 主界面页面：运行状态显示、启停控制、手动调节和菜单入口处理。 */
void ui_page_main(key_code_t key_code) {
  /* ---------- case1 运行状态屏  ---------- */
  if (key_code == KEY_CLEAR_STATISTICS && operation_configuration == 0) {
    ui_screen_id = UI_SCREEN_RUNTIME_CLEAR;
    ui_item_index = 0;
    ui_idle_timeout_ticks = 0;
    display_clear();
    display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_1, 0, 0, 0);
    display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_2, 1, 0, 0);
    display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_3, 2, 0, 0);
    display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_2, 3, 0, 0);
    display_draw_uint5(runtime_current_hour, 1, 3, 0);
    display_draw_uint2(runtime_current_minute, 1, 0xa, 0);
    display_draw_uint5(runtime_total_hour, 3, 3, 0);
    display_draw_uint2(runtime_total_minute, 3, 0xa, 0);
    return;
  }
  if (key_code == KEY_CONFIRM && operation_configuration == 0) {
    ui_screen_id = UI_SCREEN_CALIBRATION_MENU;
    ui_item_index = 0;
    ui_idle_timeout_ticks = 0;
    display_clear();
    display_draw_string(UI_STR_MAIN_CALIBRATION_LABEL, 1, 0, 0);
    display_draw_string(UI_STR_MAIN_CALIBRATION_VALUE, 3, 7, 0);
    ui_calibration_timeout_ticks = UI_CALIBRATION_TIMEOUT_TICKS;
    ui_idle_refresh_ticks = 0;
    return;
  }
  if (key_code == KEY_INITIAL_PARAMETER_PASSWORD) {
    ui_screen_id = UI_SCREEN_CALIBRATION_ACTIVE;
    ui_item_index = 0;
    ui_idle_timeout_ticks = 0;
    display_clear();
    display_draw_string(UI_STR_MAIN_RESET_LABEL, 0, 0, 0);
    display_draw_string(UI_STR_MAIN_RESTART_LABEL, 1, 0, 0);
    display_draw_string(UI_STR_MAIN_CALIBRATION_VALUE, 3, 7, 0);
    ui_calibration_timeout_ticks = UI_CALIBRATION_TIMEOUT_TICKS;
    ui_idle_refresh_ticks = 0;
    return;
  }
  if (key_code == KEY_BACK && operation_configuration == 0 && output_fault_flags != 0) {
    ui_screen_id = UI_SCREEN_STATUS_MONITOR;
    ui_statistics_timeout_ticks = UI_BLINK_PERIOD_TICKS;
    ui_item_index = 0;
    ui_idle_timeout_ticks = 0;
    display_clear();
    return;
  }
  (ui_idle_refresh_ticks)++;
  if (ui_idle_refresh_ticks >= UI_IDLE_REFRESH_TICKS) {
    ui_idle_refresh_ticks = 0;
    if (parameter_control_method == 0)
      display_draw_fixed_1dec(frequency_reference, 0, 9, 0);
    else if (parameter_control_method == 1)
      display_draw_fixed_1dec(output_reference_value, 0, 9, 0);
    else if (parameter_control_method == 2)
      display_draw_fixed_1dec(manual_reference_value, 0, 9, 0);
    display_draw_uint4(adc_voltage_output, 1, 9, 0);
    display_draw_uint4(adc_field_output, 2, 9, 0);
    if (output_fault_flags != 0) {
      ui_system_status = 0;
      display_draw_string(UI_STR_STATUS_FAULT, 3, 0xa, 0);
    } else if (operation_configuration == 0 && ui_system_status != 1) {
      ui_system_status = 1;
      display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
    }
    if (parameter_control_mode == 0 && ui_control_display_mode != 1) {
      ui_control_display_mode = 1;
      bsp_gpio_p1_20_set(1);
      bsp_gpio_p1_21_set(0);
      display_draw_string(UI_STR_CONTROL_MODE_VOLTAGE, 3, 0, 0);
    } else if (parameter_control_mode == 1 && ui_control_display_mode != 2) {
      ui_control_display_mode = 2;
      bsp_gpio_p1_20_set(0);
      bsp_gpio_p1_21_set(1);
      display_draw_string(UI_STR_CONTROL_MODE_CURRENT, 3, 0, 0);
    } else if (parameter_control_mode == 2 && ui_control_display_mode != 3) {
      ui_control_display_mode = 3;
      bsp_gpio_p1_20_set(0);
      bsp_gpio_p1_21_set(0);
      display_draw_string(UI_STR_CONTROL_MODE_MANUAL, 3, 0, 0);
    }
  }

  /* 复位/急停/启停输入需要每拍扫描，不能只在每 350 拍的整页刷新时处理。 */
  emergency_stop_debounce = input_debounce_p117();
  if (output_fault_flags != 0) {
    if (emergency_stop_debounce == 2 && parameter_auxiliary_mode == 0) { /* 复位流程 */
      output_fault_flags = 0;
      operation_configuration = 0;
      stop_pending = 1;
      stop_request = 0;
      display_draw_string(UI_STR_RESETTING, 3, 0xa, 0);
      /* 复位提示延时：外层 3000 次、内层 2000 次，每次外层完成喂狗。 */
      watchdog_delay_outer_ticks = 0;
      for (;;) {
        watchdog_delay_inner_ticks = 0;
        do {
          (watchdog_delay_inner_ticks)++;
        } while (watchdog_delay_inner_ticks < UI_WATCHDOG_DELAY_INNER_SLOW_TICKS);
        watchdog_feed();
        (watchdog_delay_outer_ticks)++;
        if (watchdog_delay_outer_ticks >= UI_WATCHDOG_DELAY_OUTER_SHORT_TICKS)
          break;
      }
      display_draw_string(UI_STR_RESTARTING, 3, 0xa, 0);
      watchdog_delay_outer_ticks = 0;
      for (;;) {
        watchdog_delay_inner_ticks = 0;
        do {
          (watchdog_delay_inner_ticks)++;
        } while (watchdog_delay_inner_ticks < UI_WATCHDOG_DELAY_INNER_SLOW_TICKS);
        watchdog_feed();
        (watchdog_delay_outer_ticks)++;
        if (watchdog_delay_outer_ticks >= UI_WATCHDOG_DELAY_OUTER_SHORT_TICKS)
          break;
      }
      while (1) {
      }
    }
  }
  if (parameter_auxiliary_mode == 1) {
    if (emergency_stop_debounce != 2 && ui_control_display_mode != 1) {
      ui_secondary_display_mode = 1;
      parameter_control_mode = 0;
      bsp_gpio_p1_20_set(1);
      bsp_gpio_p1_21_set(0);
      display_draw_string(UI_STR_CONTROL_MODE_VOLTAGE, 3, 0, 0);
    }
    if (emergency_stop_debounce == 2 && ui_control_display_mode != 2) {
      ui_secondary_display_mode = 2;
      parameter_control_mode = 1;
      bsp_gpio_p1_20_set(0);
      bsp_gpio_p1_21_set(1);
      display_draw_string(UI_STR_CONTROL_MODE_CURRENT, 3, 0, 0);
    }
  }
  if (parameter_auxiliary_mode == 2) {
    if (emergency_stop_debounce != 2)
      reset_output_state = 0;
    else
      reset_output_state = 1;
  }
  emergency_stop_debounce = input_debounce_p06();
  if (output_fault_flags == 0 && emergency_stop_debounce == 2 && parameter_emergency_stop == 0) {
    run_request = 1;
    operation_configuration = 0;
    stop_pending = 1;
    stop_request = 0;
    if (status_message_shown == 0) {
      display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
      status_message_shown = 1;
    }
    return;
  }

  if (parameter_emergency_stop == 1) {
    if (emergency_stop_debounce != 2 && ui_control_display_mode != 1) {
      ui_secondary_display_mode = 1;
      parameter_control_mode = 0;
      bsp_gpio_p1_20_set(1);
      bsp_gpio_p1_21_set(0);
      display_draw_string(UI_STR_CONTROL_MODE_VOLTAGE, 3, 0, 0);
    }
    if (emergency_stop_debounce == 2 && ui_control_display_mode != 2) {
      ui_secondary_display_mode = 2;
      parameter_control_mode = 1;
      bsp_gpio_p1_20_set(0);
      bsp_gpio_p1_21_set(1);
      display_draw_string(UI_STR_CONTROL_MODE_CURRENT, 3, 0, 0);
    }
  }
  if (parameter_emergency_stop == 2) {
    if (emergency_stop_debounce != 2)
      reset_output_state = 0;
    else
      reset_output_state = 1;
  }
  if (parameter_auxiliary_mode != 2 && parameter_emergency_stop != 2)
    reset_output_state = 0;
  ui_scan_stop_flag = input_scan_run_stop();
  if (output_fault_flags == 0 && stop_request == 0 && run_stop_state == 1 &&
      parameter_control_method == 0) {
    stop_request = 1;
    stop_pending = 0;
    run_request = 0;
    operation_configuration = 1;
    status_message_shown = 0;
    runtime_tick = 0;
    runtime_current_minute = 0;
    runtime_current_hour = 0;
    display_draw_string(UI_STR_STATUS_OUTPUT_DISABLED, 3, 0xa, 0);
  }
  if (output_fault_flags == 0 && stop_pending == 0 && run_stop_state == 0 &&
      parameter_control_method == 0) {
    stop_pending = 1;
    stop_request = 0;
    operation_configuration = 0;
    display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
  }
  if (operation_configuration == 0 && parameter_control_method != 0)
    run_stop_state = 0;
  if (output_fault_flags == 0 && stop_request == 0 &&
      (key_code == KEY_START || ui_scan_stop_flag == TERMINAL_EVENT_START)) {
    if (parameter_start_mode == 0) {
      run_stop_state = 1;
      stop_request = 1;
      stop_pending = 0;
      run_request = 0;
      operation_configuration = 1;
      status_message_shown = 0;
      runtime_tick = 0;
      runtime_current_minute = 0;
      runtime_current_hour = 0;
      display_draw_string(UI_STR_STATUS_OUTPUT_DISABLED, 3, 0xa, 0);
    } else if (ui_scan_stop_flag == TERMINAL_EVENT_START && parameter_start_mode == 1 &&
               parameter_control_method != 0) {
      run_stop_state = 1;
      stop_request = 1;
      stop_pending = 0;
      run_request = 0;
      operation_configuration = 1;
      status_message_shown = 0;
      runtime_tick = 0;
      runtime_current_minute = 0;
      runtime_current_hour = 0;
      display_draw_string(UI_STR_STATUS_OUTPUT_DISABLED, 3, 0xa, 0);
    }
  }
  if (output_fault_flags == 0 && stop_pending == 0 &&
      (key_code == KEY_STOP || ui_scan_stop_flag == TERMINAL_EVENT_STOP)) {
    if (parameter_start_mode == 0) {
      run_stop_state = 0;
      stop_pending = 1;
      stop_request = 0;
      operation_configuration = 0;
      display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
    } else if (ui_scan_stop_flag == TERMINAL_EVENT_STOP && parameter_start_mode == 1 &&
               parameter_control_method != 0) {
      run_stop_state = 0;
      stop_pending = 1;
      stop_request = 0;
      operation_configuration = 0;
      display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
    }
  }

  if (parameter_control_method == 0) {
    output_reference_value = frequency_reference;

    if (parameter_control_mode == 0)
      target_amplitude = (frequency_reference * parameter_voltage_range) / 1000;
    else if (parameter_control_mode == 1)
      target_amplitude = (frequency_reference * parameter_current_range) / 1000;
    output_reference_average = target_amplitude;
    output_secondary_reference = target_amplitude;
  } else if (parameter_control_method == 1) {
    output_reference_average = output_secondary_reference;
  } else if (parameter_control_method == 2) {
    if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
      (manual_reference_value)++;
      if (manual_reference_value > UI_REFERENCE_VALUE_MAX)
        manual_reference_value = UI_REFERENCE_VALUE_MAX;
      if (manual_reference_value < 0xa)
        manual_reference_value = 0xa;
      display_draw_fixed_1dec(manual_reference_value, 0, 9, 0);
    }
    if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
      if (manual_reference_value > 0xa)
        (manual_reference_value)--;
      else {
        manual_reference_value = 1;
        (manual_reference_value)--;
      }
      display_draw_fixed_1dec(manual_reference_value, 0, 9, 0);
    }
    output_reference_value = manual_reference_value;

    if (parameter_control_mode == 0)
      manual_scaled_output = (manual_reference_value * parameter_voltage_range) / 1000;
    else if (parameter_control_mode == 1)
      manual_scaled_output = (manual_reference_value * parameter_current_range) / 1000;
    output_reference_average =
        manual_scaled_output; /* 面板给定时使用手动缩放输出，其他控制手法沿用目标幅值计算。 */
    output_secondary_reference = manual_scaled_output;
  }
  return;
}

/* 校准菜单页面处理。 */
void ui_page_calibration_menu(key_code_t key_code) {
  /* ---------- caseA 参数密码屏  ---------- */
  if (key_code == KEY_CONFIRM) {
    ui_item_index = 0;
    while (ui_item_index < 6) {
      if (password_input_buffer_ptr[ui_item_index] != password_part_a_ptr[ui_item_index]) {
        display_clear();
        display_draw_string(UI_STR_PASSWORD_ERROR, 1, 4, 0);
        ui_delay_for_password_feedback();
        ui_screen_id = UI_SCREEN_MAIN_MENU;
        display_show_main_screen();
        return;
      }
      password_input_buffer_ptr[ui_item_index] = 0;
      (ui_item_index)++;
    }
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 0;
    display_show_static_screen();
    return;
  }
  if (key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  if (key_code != KEY_NONE) {
    if (ui_item_index < 6) {
      password_input_buffer_ptr[ui_item_index] = key_code;
      display_draw_char8('*', 1, ui_item_index + 7, 0);
      (ui_item_index)++;
    }
    return;
  }
  (ui_idle_refresh_ticks)++;
  if (ui_idle_refresh_ticks >= UI_CALIBRATION_REFRESH_TICKS) {
    ui_idle_refresh_ticks = 0;
    (ui_calibration_timeout_ticks)--;
    display_draw_number3((uint8_t)ui_calibration_timeout_ticks, 3, 6, 0);
    if (ui_calibration_timeout_ticks == 0) {
      ui_screen_id = UI_SCREEN_MAIN_MENU;
      display_show_main_screen();
      return;
    }
  }
  return;
}

/* 校准执行页面处理。 */
void ui_page_calibration_active(key_code_t key_code) {
  /* ---------- case62 初始密码屏  ---------- */
  if (key_code == KEY_CONFIRM) {
    ui_item_index = 0;
    while (ui_item_index < 6) {
      if (password_input_buffer_ptr[ui_item_index] != password_part_c_ptr[ui_item_index]) {
        display_clear();
        display_draw_string(UI_STR_PASSWORD_ERROR, 1, 4, 0);
        ui_delay_for_password_feedback();
        ui_screen_id = UI_SCREEN_MAIN_MENU;
        display_show_main_screen();
        return;
      }
      password_input_buffer_ptr[ui_item_index] = 0;
      (ui_item_index)++;
    }
    ui_screen_id = UI_SCREEN_CALIBRATION_RESULT;
    ui_item_index = 0;
    display_clear();
    display_show_calibration_screen();
    return;
  }
  if (key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  if (key_code != KEY_NONE) {
    if (ui_item_index < 6) {
      password_input_buffer_ptr[ui_item_index] = key_code;
      display_draw_char8('*', 1, ui_item_index + 7, 0);
      (ui_item_index)++;
    }
    return;
  }
  (ui_idle_refresh_ticks)++;
  if (ui_idle_refresh_ticks >= UI_CALIBRATION_REFRESH_TICKS) {
    ui_idle_refresh_ticks = 0;
    (ui_calibration_timeout_ticks)--;
    display_draw_number3((uint8_t)ui_calibration_timeout_ticks, 3, 6, 0);
    if (ui_calibration_timeout_ticks == 0) {
      ui_screen_id = UI_SCREEN_MAIN_MENU;
      display_show_main_screen();
      return;
    }
  }
  return;
}

/* 校准结果页面处理。 */
void ui_page_calibration_result(key_code_t key_code) {
  /* ---------- case63 初始参数页面 ---------- */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    if (ui_view_mode == 0)
      ui_statistics_timeout_ticks = UI_BLINK_START_TICKS;
    else
      ui_statistics_timeout_ticks = UI_BLINK_PERIOD_TICKS;
  }
  if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    parameters_sync_to_eeprom();
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  if (key_code == KEY_DOWN || key_code == KEY_UP || key_code == KEY_FAST_UP ||
      key_code == KEY_FAST_DOWN) {
    if (ui_view_mode == 0 && (key_code == KEY_DOWN || key_code == KEY_UP)) {
      ui_idle_timeout_ticks = 0;
      if (key_code == KEY_UP) {
        (ui_item_index)++;
        if (ui_item_index > 0xa)
          ui_item_index = 0xa;
      }
      if (key_code == KEY_DOWN) {
        if (ui_item_index > 0)
          (ui_item_index)--;
      }
      if (ui_item_index < 4) {
        display_draw_string(UI_STR_CALIBRATION_PAGE_TITLE, 0, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_PAGE_LINE_2, 1, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_PAGE_LINE_3, 2, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_PAGE_LINE_4, 3, 0, 0);
      }
      if (ui_item_index >= 4 && ui_item_index < 8) {
        display_draw_string(UI_STR_CALIBRATION_RESULT_TITLE_1, 0, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_TITLE_2, 1, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_TITLE_3, 2, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_TITLE_4, 3, 0, 0);
      }
      if (ui_item_index >= 8 && ui_item_index < 0xc) {
        display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_1, 0, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_2, 1, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_3, 2, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 3, 0, 0);
      }
      ui_statistics_timeout_ticks = UI_BLINK_START_TICKS;
    } else if (ui_view_mode != 0) {
      if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
        ui_idle_timeout_ticks = 0;
        if (ui_item_index == 0) {
          (parameter_current_calibration_a)++;
          if (parameter_current_calibration_a > 0x1194)
            parameter_current_calibration_a = 0x1194;
        }
        if (ui_item_index == 1) {
          (parameter_current_calibration_b)++;
          if (parameter_current_calibration_b > 0x1194)
            parameter_current_calibration_b = 0x1194;
        }
        if (ui_item_index == 2) {
          (parameter_current_calibration_c)++;
          if (parameter_current_calibration_c > 0x1194)
            parameter_current_calibration_c = 0x1194;
        }
        if (ui_item_index == 3) {
          (parameter_field_calibration)++;
          if (parameter_field_calibration > 0x1194)
            parameter_field_calibration = 0x1194;
        }
        if (ui_item_index == 4) {
          (parameter_voltage_calibration)++;
          if (parameter_voltage_calibration > 0x1194)
            parameter_voltage_calibration = 0x1194;
        }
        if (ui_item_index == 5) {
          (parameter_emergency_stop)++;
          if (parameter_emergency_stop > 2)
            parameter_emergency_stop = 2;
        }
        if (ui_item_index == 6) {
          (parameter_auxiliary_mode)++;
          if (parameter_auxiliary_mode > 2)
            parameter_auxiliary_mode = 2;
        }
        if (ui_item_index == 7) {
          (parameter_feedback_mode)++;
          if (parameter_feedback_mode > 1)
            parameter_feedback_mode = 1;
        }
        if (ui_item_index == 8) {
          (parameter_input_mode)++;
          if (parameter_input_mode > 1)
            parameter_input_mode = 1;
        }
        if (ui_item_index == 9) {
          (parameter_output_phase)++;
          if (parameter_output_phase > 1)
            parameter_output_phase = 1;
        }
        if (ui_item_index == 0xa) {
          (parameter_start_phase)++;
          if (parameter_start_phase > OUTPUT_ANGLE_FULL_DEG)
            parameter_start_phase = OUTPUT_ANGLE_FULL_DEG;
        }
      }
      if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
        ui_idle_timeout_ticks = 0;
        if (ui_item_index == 0) {
          if (parameter_current_calibration_a > 0xdac)
            (parameter_current_calibration_a)--;
        }
        if (ui_item_index == 1) {
          if (parameter_current_calibration_b > 0xdac)
            (parameter_current_calibration_b)--;
        }
        if (ui_item_index == 2) {
          if (parameter_current_calibration_c > 0xdac)
            (parameter_current_calibration_c)--;
        }
        if (ui_item_index == 3) {
          if (parameter_field_calibration > 0xdac)
            (parameter_field_calibration)--;
        }
        if (ui_item_index == 4) {
          if (parameter_voltage_calibration > 0xdac)
            (parameter_voltage_calibration)--;
        }
        if (ui_item_index == 5) {
          if (parameter_emergency_stop > 0)
            (parameter_emergency_stop)--;
        }
        if (ui_item_index == 6) {
          if (parameter_auxiliary_mode > 0)
            (parameter_auxiliary_mode)--;
        }
        if (ui_item_index == 7) {
          if (parameter_feedback_mode > 0)
            (parameter_feedback_mode)--;
        }
        if (ui_item_index == 8) {
          if (parameter_input_mode > 0)
            (parameter_input_mode)--;
        }
        if (ui_item_index == 9) {
          if (parameter_output_phase > 0)
            (parameter_output_phase)--;
        }
        if (ui_item_index == 0xa) {
          if (parameter_start_phase > 0)
            (parameter_start_phase)--;
        }
      }
      ui_statistics_timeout_ticks = UI_BLINK_START_TICKS;
    }
  }
  (ui_statistics_timeout_ticks)++;
  if (ui_statistics_timeout_ticks == UI_BLINK_ON_TICKS) {

    if (ui_item_index < 4) {
      display_draw_uint4(parameter_current_calibration_a, 0, 0xb, (ui_item_index == 0) ? 1 : 0);
      display_draw_uint4(parameter_current_calibration_b, 1, 0xb, (ui_item_index == 1) ? 1 : 0);
      display_draw_uint4(parameter_current_calibration_c, 2, 0xb, (ui_item_index == 2) ? 1 : 0);
      display_draw_uint4(parameter_field_calibration, 3, 0xb, (ui_item_index == 3) ? 1 : 0);
    } else if (ui_item_index < 8) {
      /* item4=输出电压数值 row0 */
      display_draw_uint4(parameter_voltage_calibration, 0, 0xb, (ui_item_index == 4) ? 1 : 0);

      if (parameter_emergency_stop == 0)
        display_draw_string(UI_STR_EMERGENCY_STOP_OFF, 1, 0xb, (ui_item_index == 5) ? 1 : 0);
      else if (parameter_emergency_stop == 1)
        display_draw_string(UI_STR_EMERGENCY_STOP_ON, 1, 0xb, (ui_item_index == 5) ? 1 : 0);
      else if (parameter_emergency_stop == 2)
        display_draw_string(UI_STR_EMERGENCY_STOP_AUTO, 1, 0xb, (ui_item_index == 5) ? 1 : 0);

      if (parameter_auxiliary_mode == 0)
        display_draw_string(UI_STR_AUXILIARY_MODE_OFF, 2, 0xb, (ui_item_index == 6) ? 1 : 0);
      else if (parameter_auxiliary_mode == 1)
        display_draw_string(UI_STR_EMERGENCY_STOP_ON, 2, 0xb, (ui_item_index == 6) ? 1 : 0);
      else if (parameter_auxiliary_mode == 2)
        display_draw_string(UI_STR_EMERGENCY_STOP_AUTO, 2, 0xb, (ui_item_index == 6) ? 1 : 0);
      /* item7=parameter_feedback_mode row3：==0→关闭；!=0→检测 */
      if (parameter_feedback_mode == 0)
        display_draw_string(UI_STR_OPTION_DISABLED, 3, 0xb, (ui_item_index == 7) ? 1 : 0);
      else
        display_draw_string(UI_STR_FEEDBACK_ON, 3, 0xb, (ui_item_index == 7) ? 1 : 0);
    } else if (ui_item_index < 0xc) {
      /* item8=parameter_input_mode row0：0=电压/1=电流 */
      if (parameter_input_mode == 0)
        display_draw_string(UI_STR_INPUT_MODE_ANALOG, 0, 0xb, (ui_item_index == 8) ? 1 : 0);
      else
        display_draw_string(UI_STR_INPUT_MODE_DIGITAL, 0, 0xb, (ui_item_index == 8) ? 1 : 0);
      /* item9=控制方式 row1：0=全控/1=半控 */
      if (parameter_output_phase == 0)
        display_draw_string(UI_STR_OUTPUT_PHASE_A, 1, 0xb, (ui_item_index == 9) ? 1 : 0);
      else
        display_draw_string(UI_STR_OUTPUT_PHASE_B, 1, 0xb, (ui_item_index == 9) ? 1 : 0);
      /* item0xa=起始相位 row2（8 位装入） */
      display_draw_number3((uint8_t)parameter_start_phase, 2, 0xb, (ui_item_index == 0xa) ? 1 : 0);
    }
  }
  /* 刷新节流：计数到 0x1F4 后回绕；编辑态擦除当前项数值列并重绘整页。 */
  if (ui_statistics_timeout_ticks > UI_BLINK_PERIOD_TICKS) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* 查看态提前返回。 */
    if (ui_item_index == 0)
      display_draw_string(UI_STR_CALIBRATION_RESULT_SHARED, 0, 0xb, 0);
    if (ui_item_index == 1)
      display_draw_string(UI_STR_CALIBRATION_RESULT_SHARED, 1, 0xb, 0);
    if (ui_item_index == 2)
      display_draw_string(UI_STR_CALIBRATION_RESULT_SHARED, 2, 0xb, 0);
    if (ui_item_index == 3)
      display_draw_string(UI_STR_CALIBRATION_RESULT_SHARED, 3, 0xb, 0);
    if (ui_item_index == 4)
      display_draw_string(UI_STR_CALIBRATION_RESULT_SHARED, 0, 0xb, 0);
    if (ui_item_index == 5)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 1, 0xb, 0);
    if (ui_item_index == 6)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 2, 0xb, 0);
    if (ui_item_index == 7)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 3, 0xb, 0);
    if (ui_item_index == 8)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
    if (ui_item_index == 9)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 1, 0xb, 0);
    if (ui_item_index == 0xa)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL_ALT, 2, 0xb, 0);
  }
  /* 编辑空闲超时回主屏：每帧累计，查看态帧已提前返回。 */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    parameters_sync_to_eeprom();
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  return;
}
