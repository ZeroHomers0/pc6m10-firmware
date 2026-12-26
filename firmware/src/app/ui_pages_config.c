/* 人机界面页面：PID、密码认证与语言选择。 */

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

/* PID 参数页面处理。 */
void ui_page_pid(key_code_t key_code) {
  (ui_statistics_timeout_ticks)++;
  /* key_code==1 编辑/浏览切换：ui_view_mode 在 0/1 间翻转，随之调整 O 刷新节奏 */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    if (ui_view_mode == 0)
      ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
    if (ui_view_mode == 1)
      ui_statistics_timeout_ticks = UI_BLINK_OFF_TICKS;
  }

  else if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 4;
    parameters_sync_to_eeprom();
    display_clear();
    display_draw_string(UI_STR_BASIC_LABEL_05, 0, 0, 1);
    display_draw_string(UI_STR_BASIC_LABEL_06, 1, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_07, 2, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_08, 3, 0, 0);
    if (parameter_pid_profile == 1) {
      parameter_active_gain_a = parameter_profile1_gain_a;
      parameter_active_gain_b = parameter_profile1_gain_b;
    }
    if (parameter_pid_profile == 2) {
      parameter_active_gain_a = parameter_profile2_gain_a;
      parameter_active_gain_b = parameter_profile2_gain_b;
    }
    if (parameter_pid_profile == 3) {
      parameter_active_gain_a = parameter_profile3_gain_a;
      parameter_active_gain_b = parameter_profile3_gain_b;
    }
    if (parameter_pid_profile == 4) {
      parameter_active_gain_a = parameter_profile4_gain_a;
      parameter_active_gain_b = parameter_profile4_gain_b;
    }
  }
  /* 上下键：编辑态修改当前值，查看态切换 PID 子项或页面。 */
  if (key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
      key_code == KEY_FAST_DOWN) {
    if (ui_view_mode == 1) {
      ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
      /* ---------- 编辑 ---------- */
      ui_idle_timeout_ticks = 0;
      if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
        /* 降方向 */
        if (ui_item_index == 0) {
          (parameter_pid_profile)++;
          if (parameter_pid_profile >= 4)
            parameter_pid_profile = 4;
        }
        if (ui_item_index == 1) {
          if (parameter_pid_profile == 4) {
            if (parameter_profile4_gain_a > 1)
              (parameter_profile4_gain_a)--;
          }
        }
        if (ui_item_index == 2) {
          if (parameter_pid_profile == 4) {
            if (parameter_profile4_gain_b > 1)
              (parameter_profile4_gain_b)--;
          }
        }
        if (ui_item_index == 4) {
          if (parameter_closed_loop_upper > 1)
            (parameter_closed_loop_upper)--;
        }
        if (ui_item_index == 5) {
          if (parameter_closed_loop_lower > 1)
            (parameter_closed_loop_lower)--;
        }
        if (ui_item_index == 6) {
          if (parameter_closed_loop_gain_high > 1)
            (parameter_closed_loop_gain_high)--;
        }
        if (ui_item_index == 7) {
          if (parameter_closed_loop_gain_mid > 1)
            (parameter_closed_loop_gain_mid)--;
        }
        if (ui_item_index == 8) {
          if (parameter_closed_loop_gain_low > 1)
            (parameter_closed_loop_gain_low)--;
        }
      } else {
        /* 升方向 */
        if (ui_item_index == 0) {
          if (parameter_pid_profile > 1)
            (parameter_pid_profile)--;
        }
        if (ui_item_index == 1) {
          if (parameter_pid_profile == 4) {
            (parameter_profile4_gain_a)++;
            if (parameter_profile4_gain_a >= 0x80)
              parameter_profile4_gain_a = 0x80;
          }
        }
        if (ui_item_index == 2) {
          if (parameter_pid_profile == 4) {
            (parameter_profile4_gain_b)++;
            if (parameter_profile4_gain_b >= 0x80)
              parameter_profile4_gain_b = 0x80;
          }
        }
        if (ui_item_index == 4) {
          (parameter_closed_loop_upper)++;
          if (parameter_closed_loop_upper >= UI_CLOSED_LOOP_UPPER_MAX)
            parameter_closed_loop_upper = UI_CLOSED_LOOP_UPPER_MAX;
        }
        if (ui_item_index == 5) {
          (parameter_closed_loop_lower)++;
          if (parameter_closed_loop_lower > parameter_closed_loop_upper)
            parameter_closed_loop_lower = parameter_closed_loop_upper;
        }
        if (ui_item_index == 6) {
          (parameter_closed_loop_gain_high)++;
          if (parameter_closed_loop_gain_high >= UI_CLOSED_LOOP_UPPER_MAX)
            parameter_closed_loop_gain_high = UI_CLOSED_LOOP_UPPER_MAX;
        }
        if (ui_item_index == 7) {
          (parameter_closed_loop_gain_mid)++;
          if (parameter_closed_loop_gain_mid > parameter_closed_loop_gain_high)
            parameter_closed_loop_gain_mid = parameter_closed_loop_gain_high;
        }
        if (ui_item_index == 8) {
          (parameter_closed_loop_gain_low)++;
          if (parameter_closed_loop_gain_low > parameter_closed_loop_gain_mid)
            parameter_closed_loop_gain_low = parameter_closed_loop_gain_mid;
        }
      }
    } else if ((key_code == KEY_DOWN || key_code == KEY_UP) && parameter_pid_profile == 4) {
      /* ---------- 导航：切换子项页标题 ---------- */
      ui_idle_timeout_ticks = 0;
      ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
      if (key_code == KEY_UP) {
        (ui_item_index)++;
        if (ui_item_index > 8)
          ui_item_index = 8;
      }
      if (key_code == KEY_DOWN) {
        if (ui_item_index > 0)
          (ui_item_index)--;
      }
      if (ui_item_index < 4) {
        display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_01, 0, 0, 0);
        display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_02, 1, 0, 0);
        display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_03, 2, 0, 0);
        display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_04, 3, 0, 0);
      }
      if (ui_item_index >= 4 && ui_item_index < 8) {
        display_draw_string(UI_STR_PID_PAGE_LABEL_01, 0, 0, 0);
        display_draw_string(UI_STR_PID_PAGE_LABEL_02, 1, 0, 0);
        display_draw_string(UI_STR_PID_PAGE_LABEL_03, 2, 0, 0);
        display_draw_string(UI_STR_PID_PAGE_LABEL_04, 3, 0, 0);
      }
      if (ui_item_index >= 8 && ui_item_index < 0xc) {
        display_draw_string(UI_STR_PID_PAGE_SHARED, 0, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 1, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 2, 0, 0);
        display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 3, 0, 0);
      }
    }
  }
  /* ---------- 刷新区：ui_statistics_timeout_ticks 计到 UI_BLINK_ON_TICKS 时按
   * ui_item_index 重绘 ---------- */
  if (ui_statistics_timeout_ticks == UI_BLINK_ON_TICKS) {
    if (ui_item_index < 4) {
      /* 模式名 row0 col0xb */
      if (ui_item_index == 0) {
        if (parameter_pid_profile == 1)
          display_draw_string(UI_STR_PID_PROFILE_1, 0, 0xb, 1);
        if (parameter_pid_profile == 2)
          display_draw_string(UI_STR_PID_PROFILE_2, 0, 0xb, 1);
        if (parameter_pid_profile == 3)
          display_draw_string(UI_STR_PID_PROFILE_3, 0, 0xb, 1);
        if (parameter_pid_profile == 4)
          display_draw_string(UI_STR_PID_PROFILE_4, 0, 0xb, 1);
      } else {
        if (parameter_pid_profile == 1)
          display_draw_string(UI_STR_PID_PROFILE_1, 0, 0xb, 0);
        if (parameter_pid_profile == 2)
          display_draw_string(UI_STR_PID_PROFILE_2, 0, 0xb, 0);
        if (parameter_pid_profile == 3)
          display_draw_string(UI_STR_PID_PROFILE_3, 0, 0xb, 0);
        if (parameter_pid_profile == 4)
          display_draw_string(UI_STR_PID_PROFILE_4, 0, 0xb, 0);
      }

      if (ui_item_index == 1) {
        if (parameter_pid_profile == 1)
          display_draw_uint4(parameter_profile1_gain_a, 1, 0xb, 1);
        if (parameter_pid_profile == 2)
          display_draw_uint4(parameter_profile2_gain_a, 1, 0xb, 1);
        if (parameter_pid_profile == 3)
          display_draw_uint4(parameter_profile3_gain_a, 1, 0xb, 1);
        if (parameter_pid_profile == 4)
          display_draw_uint4(parameter_profile4_gain_a, 1, 0xb, 1);
      } else {
        if (parameter_pid_profile == 1)
          display_draw_uint4(parameter_profile1_gain_a, 1, 0xb, 0);
        if (parameter_pid_profile == 2)
          display_draw_uint4(parameter_profile2_gain_a, 1, 0xb, 0);
        if (parameter_pid_profile == 3)
          display_draw_uint4(parameter_profile3_gain_a, 1, 0xb, 0);
        if (parameter_pid_profile == 4)
          display_draw_uint4(parameter_profile4_gain_a, 1, 0xb, 0);
      }

      if (ui_item_index == 2) {
        if (parameter_pid_profile == 1)
          display_draw_uint4(parameter_profile1_gain_b, 2, 0xb, 1);
        if (parameter_pid_profile == 2)
          display_draw_uint4(parameter_profile2_gain_b, 2, 0xb, 1);
        if (parameter_pid_profile == 3)
          display_draw_uint4(parameter_profile3_gain_b, 2, 0xb, 1);
        if (parameter_pid_profile == 4)
          display_draw_uint4(parameter_profile4_gain_b, 2, 0xb, 1);
      } else {
        if (parameter_pid_profile == 1)
          display_draw_uint4(parameter_profile1_gain_b, 2, 0xb, 0);
        if (parameter_pid_profile == 2)
          display_draw_uint4(parameter_profile2_gain_b, 2, 0xb, 0);
        if (parameter_pid_profile == 3)
          display_draw_uint4(parameter_profile3_gain_b, 2, 0xb, 0);
        if (parameter_pid_profile == 4)
          display_draw_uint4(parameter_profile4_gain_b, 2, 0xb, 0);
      }
      /* 前四项仅显示模式/P/I 三行，项 3 无对应数值。 */

    } else if (ui_item_index < 8) {

      if (ui_item_index == 4)
        display_draw_uint4(parameter_closed_loop_upper, 0, 0xb, 1);
      else
        display_draw_uint4(parameter_closed_loop_upper, 0, 0xb, 0);
      if (ui_item_index == 5)
        display_draw_uint4(parameter_closed_loop_lower, 1, 0xb, 1);
      else
        display_draw_uint4(parameter_closed_loop_lower, 1, 0xb, 0);
      if (ui_item_index == 6)
        display_draw_uint4(parameter_closed_loop_gain_high, 2, 0xb, 1);
      else
        display_draw_uint4(parameter_closed_loop_gain_high, 2, 0xb, 0);
      if (ui_item_index == 7)
        display_draw_uint4(parameter_closed_loop_gain_mid, 3, 0xb, 1);
      else
        display_draw_uint4(parameter_closed_loop_gain_mid, 3, 0xb, 0);
    } else if (ui_item_index >= 8 && ui_item_index < 0xc) {

      if (ui_item_index == 8)
        display_draw_uint4(parameter_closed_loop_gain_low, 0, 0xb, 1);
      else
        display_draw_uint4(parameter_closed_loop_gain_low, 0, 0xb, 0);
    }
  }
  /* ---------- 超时清高亮 ---------- */
  if (ui_statistics_timeout_ticks > UI_BLINK_PERIOD_TICKS) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* b.adjusted_value 回到 case1 主界面 */
    /* 按 ui_item_index 清当前行 */
    if (ui_item_index == 0)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
    if (ui_item_index == 1)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 1, 0xb, 0);
    if (ui_item_index == 2)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 2, 0xb, 0);
    if (ui_item_index == 3)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 3, 0xb, 0);
    if (ui_item_index == 4)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
    if (ui_item_index == 5)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 1, 0xb, 0);
    if (ui_item_index == 6)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 2, 0xb, 0);
    if (ui_item_index == 7)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 3, 0xb, 0);
    if (ui_item_index == 8)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
  }
  /* ---------- 超时尾 ---------- */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_VERY_LONG_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

/* 密码输入与认证页面处理。 */
void ui_page_authentication(key_code_t key_code) {
  /* ---- key_code==4 回主菜单 ---- */
  if (key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    ui_idle_timeout_ticks = 0;
    return;
  }

  /* ---- key_code==1 且当前停机 → 初始参数屏 ---- */
  if (key_code == KEY_CONFIRM && operation_configuration == 0) {
    display_clear();
    ui_screen_id = 0xa;
    ui_item_index = 0;
    ui_idle_timeout_ticks = 0;
    ui_calibration_timeout_ticks = UI_CALIBRATION_TIMEOUT_TICKS;
    ui_idle_refresh_ticks = 0;
    display_draw_string(UI_STR_MAIN_CALIBRATION_LABEL, 1, 0, 0);
    display_draw_string(UI_STR_MAIN_CALIBRATION_VALUE, 3, 7, 0);
    return;
  }

  /* ---- ui_idle_refresh_ticks 周期刷新 + 继电器/模式切换 ---- */
  (ui_idle_refresh_ticks)++;
  if (ui_idle_refresh_ticks >= UI_IDLE_REFRESH_TICKS) {
    ui_idle_refresh_ticks = 0;
    display_draw_uint4(adc_output_current_a, 0, 9, 0);
    display_draw_uint4(adc_output_current_b, 1, 9, 0);
    display_draw_uint4(adc_output_current_c, 2, 9, 0);
    if (output_fault_flags != 0) {
      ui_system_status = 0;
      display_draw_string(UI_STR_STATUS_FAULT, 3, 0xa, 0);
    } else if (operation_configuration == 0 && ui_system_status != 1) {
      ui_system_status = 1;
      display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
    }
    if (parameter_control_mode == 0) {
      if (ui_control_display_mode != 1) {
        ui_control_display_mode = 1;
        bsp_gpio_p1_20_set(1);
        bsp_gpio_p1_21_set(0);
        display_draw_string(UI_STR_CONTROL_MODE_VOLTAGE, 3, 0, 0);
      } /* 仅当控制方式与显示状态变化时重绘控制方式文本。 */
    }
    if (parameter_control_mode == 1) {
      if (ui_control_display_mode != 2) {
        ui_control_display_mode = 2;
        bsp_gpio_p1_20_set(0);
        bsp_gpio_p1_21_set(1);
        display_draw_string(UI_STR_CONTROL_MODE_CURRENT, 3, 0, 0);
      }
    }
    if (parameter_control_mode == 2) {
      if (ui_control_display_mode != 3) {
        ui_control_display_mode = 3;
        bsp_gpio_p1_20_set(0);
        bsp_gpio_p1_21_set(0);
        display_draw_string(UI_STR_CONTROL_MODE_MANUAL, 3, 0, 0);
      }
    }
  }

  /* ---- 状态机：复位按键去抖 → 故障停机斜坡 / STOP 段 ---- */
  emergency_stop_debounce = input_debounce_p117();
  if (output_fault_flags != 0 && emergency_stop_debounce == 2) {
    if (parameter_auxiliary_mode == 0) {
      output_fault_flags = 0;
      operation_configuration = 0;
      stop_pending = 1;
      stop_request = 0;
      display_draw_string(UI_STR_RESETTING, 3, 0xa, 0);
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
      for (;;) {
      } /* 故障停机后锁定，等待看门狗复位。 */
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
    if (emergency_stop_debounce == 2)
      reset_output_state = 1;
  }
  emergency_stop_debounce = input_debounce_p06(); /* 读取急停输入去抖结果。 */

  /* ---- 故障/急停/启停逻辑 ---- */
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
    if (emergency_stop_debounce == 2)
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
      parameter_control_method == 0) { /* 停止状态处理。 */
    stop_pending = 1;
    stop_request = 0;
    operation_configuration = 0;
    display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
  }
  if (operation_configuration == 0 && parameter_control_method != 0)
    run_stop_state = 0;
  if (output_fault_flags == 0 && stop_request == 0) {
    if (key_code == KEY_START || ui_scan_stop_flag == TERMINAL_EVENT_START) {
      if (parameter_start_mode == 0 ||
          (ui_scan_stop_flag == TERMINAL_EVENT_START && parameter_start_mode == 1 &&
           parameter_control_method != 0)) {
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
  }
  if (output_fault_flags == 0 && stop_pending == 0) {
    if (key_code == KEY_STOP || ui_scan_stop_flag == TERMINAL_EVENT_STOP) {
      if (parameter_start_mode == 0 ||
          (ui_scan_stop_flag == TERMINAL_EVENT_STOP && parameter_start_mode == 1 &&
           parameter_control_method != 0)) {
        run_stop_state = 0;
        stop_pending = 1;
        stop_request = 0;
        operation_configuration = 0;
        display_draw_string(UI_STR_STATUS_RUNNING, 3, 0xa, 0);
      }
    }
  }

  /* ---- 幅值/频率计算 + 手动调节 ---- */
  if (parameter_control_method == 0) {
    output_reference_value = frequency_reference;
    if (parameter_control_mode == 0)
      target_amplitude = (frequency_reference * parameter_voltage_range) / 1000;
    if (parameter_control_mode == 1)
      target_amplitude = (frequency_reference * parameter_current_range) / 1000;
    output_reference_average = target_amplitude;
    output_secondary_reference = target_amplitude;
  }
  if (parameter_control_method == 1)
    output_reference_average = output_secondary_reference;
  if (parameter_control_method == 2) {
    if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
      (manual_reference_value)++;
      if (manual_reference_value >= UI_REFERENCE_VALUE_MAX)
        manual_reference_value = UI_REFERENCE_VALUE_MAX;
      if (manual_reference_value <= 0xa)
        manual_reference_value = 0xa;
      display_draw_fixed_1dec(manual_reference_value, 0, 9, 0);
    }
    if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
      if (manual_reference_value <= 0xa)
        manual_reference_value = 0x1;
      (manual_reference_value)--;
      display_draw_fixed_1dec(manual_reference_value, 0, 9, 0);
    }
    output_reference_value = manual_reference_value;
    if (parameter_control_mode == 0)
      manual_scaled_output = (manual_reference_value * parameter_voltage_range) / 1000;
    if (parameter_control_mode == 1)
      manual_scaled_output = (manual_reference_value * parameter_current_range) / 1000;
    output_reference_average = manual_scaled_output;
    output_secondary_reference = manual_scaled_output;
  }

  /* ---- 超时尾 ---- */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

/* 显示语言设置页面处理。 */
void ui_page_language(key_code_t key_code) {
  if (key_code == KEY_UP || key_code == KEY_DOWN) {
    ui_item_index =
        (ui_item_index == UI_LANGUAGE_CHINESE) ? UI_LANGUAGE_ENGLISH : UI_LANGUAGE_CHINESE;
    ui_idle_timeout_ticks = 0;
    display_draw_string(UI_TEXT_LANGUAGE_ZH, 1, 0, ui_item_index == UI_LANGUAGE_CHINESE);
    display_draw_string(UI_TEXT_LANGUAGE_EN, 2, 0, ui_item_index == UI_LANGUAGE_ENGLISH);
  }
  if (key_code == KEY_CONFIRM)
    ui_language_save(ui_item_index);
  if (key_code == KEY_CONFIRM || key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 8;
    display_clear();
    display_draw_string(UI_TEXT_MENU_LANGUAGE, 0, 0, 1);
    return;
  }
  if (++(ui_idle_timeout_ticks) >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
}
