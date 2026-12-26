/* 人机界面页面：基础参数列表与编辑。 */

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

static void ui_draw_basic_parameter_item(uint32_t item_index, uint32_t row, uint32_t highlight) {
  switch (item_index) {
  case 0:
    if (parameter_control_mode == 0) {
      display_draw_string(UI_STR_CONTROL_MODE_OPTION_1, row, 0xb, highlight);
      bsp_gpio_p1_20_set(1);
      bsp_gpio_p1_21_set(0);
    } else if (parameter_control_mode == 1) {
      display_draw_string(UI_STR_CONTROL_MODE_OPTION_2, row, 0xb, highlight);
      bsp_gpio_p1_20_set(0);
      bsp_gpio_p1_21_set(1);
    } else if (parameter_control_mode == 2) {
      display_draw_string(UI_STR_CONTROL_MODE_OPTION_3, row, 0xb, highlight);
      bsp_gpio_p1_20_set(0);
      bsp_gpio_p1_21_set(0);
    }
    break;
  case 1:
    display_draw_uint4(parameter_voltage_range, row, 0xb, highlight);
    break;
  case 2:
    display_draw_uint4(parameter_current_range, row, 0xb, highlight);
    break;
  case 3:
    display_draw_uint4(parameter_transformer_ratio, row, 0xb, highlight);
    break;

  case 4:
    if (parameter_voltage_range >= parameter_voltage_limit) {
      display_draw_uint4(parameter_voltage_limit, row, 0xb, highlight);
      display_draw_string(UI_STR_UNIT_VOLT, row, 0xf, 0);
    } else {
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    }
    break;
  case 5:
    if (parameter_current_range >= parameter_current_limit) {
      display_draw_uint4(parameter_current_limit, row, 0xb, highlight);
      display_draw_string(UI_STR_UNIT_AMPERE, row, 0xf, 0);
    } else {
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    }
    break;
  case 6:
    display_draw_uint4(parameter_soft_start_time, row, 0xb, highlight);
    break;
  case 7:
    display_draw_uint4(parameter_soft_stop_time, row, 0xb, highlight);
    break;
  case 8:
    display_draw_number3((uint8_t)parameter_phase_limit, row, 0xb, highlight);
    break;
  case 9:
    display_draw_signed_angle(parameter_master_slave_offset, row, 0xb, highlight);
    break;
  case 10:
    if (parameter_control_method == 0)
      display_draw_string(UI_STR_START_MODE_OPTION_1, row, 0xb, highlight);
    else if (parameter_control_method == 1)
      display_draw_string(UI_STR_START_MODE_OPTION_2, row, 0xb, highlight);
    else if (parameter_control_method == 2)
      display_draw_string(UI_STR_START_MODE_OPTION_3, row, 0xb, highlight);
    break;
  case 11:
    if (parameter_start_mode == 0)
      display_draw_string(UI_STR_START_MODE_OPTION_4, row, 0xb, highlight);
    else
      display_draw_string(UI_STR_START_MODE_OPTION_5, row, 0xb, highlight);
    break;
  case 12:
    if (parameter_emergency_stop == 0)
      display_draw_string(UI_STR_EMERGENCY_STOP_OFF, row, 0xb, highlight);
    else if (parameter_emergency_stop == 1)
      display_draw_string(UI_STR_EMERGENCY_STOP_ON, row, 0xb, highlight);
    else if (parameter_emergency_stop == 2)
      display_draw_string(UI_STR_EMERGENCY_STOP_AUTO, row, 0xb, highlight);
    break;
  case 13:
    if (parameter_feedback_mode == 0)
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    else
      display_draw_string(UI_STR_FEEDBACK_ON, row, 0xb, highlight);
    break;
  case 14:
    if (parameter_input_mode == 0)
      display_draw_string(UI_STR_INPUT_MODE_ANALOG, row, 0xb, highlight);
    else
      display_draw_string(UI_STR_INPUT_MODE_DIGITAL, row, 0xb, highlight);
    break;
  case 15:
    display_draw_number3((uint8_t)parameter_start_phase, row, 0xb, highlight);
    break;
  }
}

/* 重绘基本参数页当前页的 4 个项目，当前项高亮显示。 */
static void ui_draw_basic_parameter_page(uint32_t item_index) {
  uint32_t page = item_index >> 2;
  uint32_t item_offset;
  for (item_offset = 0; item_offset < 4; item_offset++)
    ui_draw_basic_parameter_item((page << 2) + item_offset, item_offset,
                                 ((page << 2) + item_offset) == item_index ? 1 : 0);
}

/* 基本参数列表页面处理。 */
void ui_page_basic_parameters(key_code_t key_code) {

  if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  if (key_code == KEY_DOWN || key_code == KEY_UP) {
    ui_idle_timeout_ticks = 0;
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
      display_draw_string(UI_STR_BASIC_LABEL_01, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_02, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_03, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_04, 3, 0, 0);
    }
    if (ui_item_index >= 4 && ui_item_index < 8) {
      display_draw_string(UI_STR_BASIC_LABEL_05, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_06, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_07, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_08, 3, 0, 0);
    }
    if (ui_item_index >= 8 && ui_item_index < 0xc) {
      display_draw_string(UI_TEXT_MENU_LANGUAGE, 0, 0, 0);
      display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 1, 0, 0);
      display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 2, 0, 0);
      display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 3, 0, 0);
    }
    if (ui_item_index == 0)
      display_draw_string(UI_STR_BASIC_LABEL_01, 0, 0, 1);
    if (ui_item_index == 1)
      display_draw_string(UI_STR_BASIC_LABEL_02, 1, 0, 1);
    if (ui_item_index == 2)
      display_draw_string(UI_STR_BASIC_LABEL_03, 2, 0, 1);
    if (ui_item_index == 3)
      display_draw_string(UI_STR_BASIC_LABEL_04, 3, 0, 1);
    if (ui_item_index == 4)
      display_draw_string(UI_STR_BASIC_LABEL_05, 0, 0, 1);
    if (ui_item_index == 5)
      display_draw_string(UI_STR_BASIC_LABEL_06, 1, 0, 1);
    if (ui_item_index == 6)
      display_draw_string(UI_STR_BASIC_LABEL_07, 2, 0, 1);
    if (ui_item_index == 7)
      display_draw_string(UI_STR_BASIC_LABEL_08, 3, 0, 1);
    if (ui_item_index == 8)
      display_draw_string(UI_TEXT_MENU_LANGUAGE, 0, 0, 1);
  }
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    ui_view_mode = 0;
    if (ui_item_index == 0) {
      ui_screen_id = UI_SCREEN_BASIC_PARAMETER_EDIT;
      ui_item_index = 0;
      display_draw_string(UI_STR_BASIC_LABEL_10, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_11, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_12, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_13, 3, 0, 0);
      if (parameter_control_mode == 0) {
        display_draw_string(UI_STR_CONTROL_MODE_OPTION_1, 0, 0xb, 1);
        bsp_gpio_p1_20_set(1);
        bsp_gpio_p1_21_set(0);
      }
      if (parameter_control_mode == 1) {
        display_draw_string(UI_STR_CONTROL_MODE_OPTION_2, 0, 0xb, 1);
        bsp_gpio_p1_20_set(0);
        bsp_gpio_p1_21_set(1);
      }
      if (parameter_control_mode == 2) {
        display_draw_string(UI_STR_CONTROL_MODE_OPTION_3, 0, 0xb, 1);
        bsp_gpio_p1_20_set(0);
        bsp_gpio_p1_21_set(0);
      }
      display_draw_uint4(parameter_voltage_range, 1, 0xb, 0);
      display_draw_uint4(parameter_current_range, 2, 0xb, 0);
      display_draw_uint4(parameter_transformer_ratio, 3, 0xb, 0);
      ui_statistics_timeout_ticks = UI_BLINK_START_TICKS;
    }
    if (ui_item_index == 1) {
      ui_screen_id = UI_SCREEN_PROTECTION_PARAMETERS;
      ui_item_index = 0;
      display_draw_string(UI_STR_BASIC_RESULT_01, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_RESULT_02, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_RESULT_03, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_RESULT_04, 3, 0, 0);
      display_draw_uint4(parameter_overvoltage_limit, 0, 0xb, 1);
      display_draw_uint4(parameter_overvoltage_time, 1, 0xb, 0);
      display_draw_uint4(parameter_undervoltage_limit, 2, 0xb, 0);
      display_draw_uint4(parameter_undervoltage_time, 3, 0xb, 0);
      ui_statistics_timeout_ticks = UI_BLINK_START_TICKS;
    }
    if (ui_item_index == 2) {
      ui_screen_id = UI_SCREEN_COMMUNICATION_PARAMETERS;
      ui_item_index = 0;
      display_draw_string(UI_STR_COMMUNICATION_LABEL_01, 0, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_02, 1, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_03, 2, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_04, 3, 0, 0);
      display_draw_uint5(communication_address, 0, 0xb, 1);
      display_draw_uint6(baud_rate_runtime_table_ptr[baud_rate_index], 1, 0xa, 0);
      if (communication_parity == 0)
        display_draw_string(UI_STR_PARITY_EVEN, 2, 0xa, 0);
      if (communication_parity == 1)
        display_draw_string(UI_STR_PARITY_ODD, 2, 0xa, 0);
      if (communication_parity == 2)
        display_draw_string(UI_STR_PARITY_NONE, 2, 0xa, 0);
      if (communication_check == 0)
        display_draw_string(UI_STR_OPTION_DISABLED, 3, 0xb, 0);
      else if (communication_check == 1)
        display_draw_string(UI_STR_OPTION_ENABLED, 3, 0xb, 0);
      ui_statistics_timeout_ticks = UI_BLINK_START_TICKS;
    }
    if (ui_item_index == 3) {
      ui_screen_id = UI_SCREEN_RUNTIME_HOURS;
      ui_item_index = 0;
      watchdog_delay_outer_ticks = 0;
      display_clear();

      display_draw_string(UI_STR_MAIN_CALIBRATION_LABEL, 1, 0, 0);
    }
    if (ui_item_index == 4) {
      ui_screen_id = UI_SCREEN_PID_PARAMETERS;
      ui_item_index = 0;
      display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_01, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_02, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_03, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_PID_GROUP_LABEL_04, 3, 0, 0);
      if (parameter_pid_profile == 1) {
        display_draw_string(UI_STR_PID_PROFILE_1, 0, 0xb, 1);
        display_draw_uint4(parameter_profile1_gain_a, 1, 0xb, 0);
        display_draw_uint4(parameter_profile1_gain_b, 2, 0xb, 0);
      }
      if (parameter_pid_profile == 2) {
        display_draw_string(UI_STR_PID_PROFILE_2, 0, 0xb, 1);
        display_draw_uint4(parameter_profile2_gain_a, 1, 0xb, 0);
        display_draw_uint4(parameter_profile1_gain_b, 2, 0xb, 0);
      }
      if (parameter_pid_profile == 3) {
        display_draw_string(UI_STR_PID_PROFILE_3, 0, 0xb, 1);
        display_draw_uint4(parameter_profile3_gain_a, 1, 0xb, 0);
        display_draw_uint4(parameter_profile3_gain_b, 2, 0xb, 0);
      }
      if (parameter_pid_profile == 4) {
        display_draw_string(UI_STR_PID_PROFILE_4, 0, 0xb, 1);
        display_draw_uint4(parameter_profile4_gain_a, 1, 0xb, 0);
        display_draw_uint4(parameter_profile4_gain_b, 2, 0xb, 0);
      }
      ui_statistics_timeout_ticks = UI_BLINK_START_TICKS;
    }
    if (ui_item_index == 5) {
      ui_screen_id = UI_SCREEN_PHASE_CALIBRATION;
      ui_item_index = 0;
      display_clear();
      display_draw_string(UI_STR_PHASE_CALIBRATION_LABEL_1, 0, 4, 0);
      display_draw_string(UI_STR_PHASE_CALIBRATION_LABEL_2, 1, 2, 0);
      display_draw_string(UI_STR_PHASE_CALIBRATION_LABEL_3, 2, 2, 0);
      display_draw_offset(frequency_adjustment, 2, 7, 1);
      display_draw_string(UI_STR_PHASE_CALIBRATION_LABEL_4, 3, 0, 0);
    }
    if (ui_item_index == 6) {
      ui_screen_id = 0xb;
      ui_item_index = 0;
      watchdog_delay_outer_ticks = 0;
      display_clear();
      display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_1, 0, 0, 0);
      display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_2, 1, 0, 0);
      display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_3, 2, 0, 0);
      display_draw_string(UI_STR_MAIN_RUNTIME_LABEL_2, 3, 0, 0);
      display_draw_uint5(runtime_current_hour, 1, 3, 0);
      display_draw_uint2(runtime_current_minute, 1, 0xa, 0);
      display_draw_uint5(runtime_total_hour, 3, 3, 0);
      display_draw_uint2(runtime_total_minute, 3, 0xa, 0);
    }
    if (ui_item_index == 7) {
      ui_screen_id = UI_SCREEN_VERSION;
      ui_item_index = 0;
      display_clear();
      display_draw_string(UI_STR_BASIC_MANUAL_BALANCE_LABEL_1, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_MANUAL_BALANCE_LABEL_2, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_MANUAL_BALANCE_LABEL_3, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_MANUAL_BALANCE_LABEL_4, 3, 0, 0);
    }
    if (ui_item_index == 8) {
      ui_screen_id = UI_SCREEN_LANGUAGE;
      ui_item_index = ui_language_get();
      display_clear();
      display_draw_string(UI_TEXT_LANGUAGE_TITLE, 0, 0, 0);
      display_draw_string(UI_TEXT_LANGUAGE_ZH, 1, 0, ui_item_index == UI_LANGUAGE_CHINESE);
      display_draw_string(UI_TEXT_LANGUAGE_EN, 2, 0, ui_item_index == UI_LANGUAGE_ENGLISH);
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

/* 基本参数编辑页面处理。 */
void ui_page_basic_parameter_edit(key_code_t key_code) {
  uint32_t item_index = ui_item_index; /* 当前编辑项目号。 */

  /* 每次调用先推进刷新计数；按键分支随后更新最终状态。 */
  (ui_statistics_timeout_ticks)++;

  /* ---- key_code==1：在 查看/编辑 之间切换 ui_view_mode，并复位修改空闲计时 ---- */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
    if (ui_view_mode == 1)
      ui_statistics_timeout_ticks = UI_BLINK_OFF_TICKS;
  }

  /* ---- key_code==4：保存并退回 参数子菜单(type2 屏) ---- */
  else if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 0;
    parameters_sync_to_eeprom();
    display_clear();
    display_draw_string(UI_STR_STATIC_PAGE_TITLE, 0, 0, 1);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_2, 1, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_3, 2, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_4, 3, 0, 0);
  }

  /* ---- key_code==2/3 且 *ui_view_mode==0：项间导航 (ui_item_index=0..15) ---- */
  else if ((key_code == KEY_DOWN || key_code == KEY_UP) && ui_view_mode == 0) {
    ui_idle_timeout_ticks = 0;
    if (key_code == KEY_UP) {
      (ui_item_index)++;
      if (ui_item_index > 0xf)
        ui_item_index = 0xf;
    } else {
      if (ui_item_index > 0)
        (ui_item_index)--;
    }
    ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
    /* 重绘新项所在页标题(值列清空)；值由尾部整页重绘恢复 */
    item_index = ui_item_index;
    switch (item_index >> 2) {
    case 0:
      display_draw_string(UI_STR_BASIC_LABEL_10, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_11, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_12, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_LABEL_13, 3, 0, 0);
      break;
    case 1:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_01, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_02, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_03, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_04, 3, 0, 0);
      break;
    case 2:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_05, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_06, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_07, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_08, 3, 0, 0);
      break;
    case 3:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_09, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_10, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_11, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_12, 3, 0, 0);
      break;
    }
  }

  /* ---- key_code==2/0x16/3/0x21 且 *ui_view_mode==1：修改当前项值 ---- */
  else if ((key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
            key_code == KEY_FAST_DOWN) &&
           ui_view_mode == 1) {
    ui_idle_timeout_ticks = 0;
    ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
    item_index = ui_item_index;
    /* 步进：数字项 key_code == KEY_FAST_UP 快加 +5、key_code == KEY_FAST_DOWN 快减 -5 */
    if (item_index >= 1 && item_index <= 5) {
      if (key_code == KEY_FAST_UP) { /* 快加 +5 */
        if (item_index == 1) {
          parameter_voltage_range += 5;
          if (parameter_voltage_range > 0x1770)
            parameter_voltage_range = 0x1770;
        } else if (item_index == 2) {
          parameter_current_range += 5;
          if (parameter_current_range > 0x1770)
            parameter_current_range = 0x1770;
        } else if (item_index == 3) {
          parameter_transformer_ratio += 5;
          if (parameter_transformer_ratio > 0x1770)
            parameter_transformer_ratio = 0x1770;
        } else if (item_index == 4) {
          parameter_voltage_limit += 5;
          if (parameter_voltage_limit > parameter_voltage_range + 1)
            parameter_voltage_limit = parameter_voltage_range + 1;
        } else {
          parameter_current_limit += 5;
          if (parameter_current_limit > parameter_current_range + 1)
            parameter_current_limit = parameter_current_range + 1;
        }
      } else if (key_code == KEY_FAST_DOWN) { /* 快减 -5 (数字项下限 0xf) */
        if (item_index == 1) {
          if (parameter_voltage_range < 0x10)
            parameter_voltage_range = 0xf;
          parameter_voltage_range -= 5;
        } else if (item_index == 2) {
          if (parameter_current_range < 0x10)
            parameter_current_range = 0xf;
          parameter_current_range -= 5;
        } else if (item_index == 3) {
          if (parameter_transformer_ratio < 0x10)
            parameter_transformer_ratio = 0xf;
          parameter_transformer_ratio -= 5;
        } else if (item_index == 4) {
          if (parameter_voltage_limit < 0x10)
            parameter_voltage_limit = 0xf;
          parameter_voltage_limit -= 5;
        } else {
          if (parameter_current_limit < 0x10)
            parameter_current_limit = 0xf;
          parameter_current_limit -= 5;
        }
      } else { /* key_code==2/3：+1/-1 */
        if (key_code == KEY_DOWN) {
          if (item_index == 1) {
            (parameter_voltage_range)++;
            if (parameter_voltage_range > 0x1770)
              parameter_voltage_range = 0x1770;
          } else if (item_index == 2) {
            (parameter_current_range)++;
            if (parameter_current_range > 0x1770)
              parameter_current_range = 0x1770;
          } else if (item_index == 3) {
            (parameter_transformer_ratio)++;
            if (parameter_transformer_ratio > 0x1770)
              parameter_transformer_ratio = 0x1770;
          } else if (item_index == 4) {
            (parameter_voltage_limit)++;
            if (parameter_voltage_limit > parameter_voltage_range + 1)
              parameter_voltage_limit = parameter_voltage_range + 1;
          } else {
            (parameter_current_limit)++;
            if (parameter_current_limit > parameter_current_range + 1)
              parameter_current_limit = parameter_current_range + 1;
          }
        } else { /* key_code==3：-1 (数字项下限 0xb) */
          if (item_index == 1) {
            if (parameter_voltage_range > 0xa)
              (parameter_voltage_range)--;
          } else if (item_index == 2) {
            if (parameter_current_range > 0xa)
              (parameter_current_range)--;
          } else if (item_index == 3) {
            if (parameter_transformer_ratio > 0xa)
              (parameter_transformer_ratio)--;
          } else if (item_index == 4) {
            if (parameter_voltage_limit > 0xa)
              (parameter_voltage_limit)--;
          } else {
            if (parameter_current_limit > 0xa)
              (parameter_current_limit)--;
          }
        }
      }
    } else {
      /* 非数字项(0,6..15)：key_code==2/0x16 +1、key_code==3/0x21 -1 */
      if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) { /* 减 */
        switch (item_index) {
        case 0:
          if (parameter_control_mode == 0)
            parameter_control_mode = 3;
          (parameter_control_mode)--;
          break;
        case 6:
          if (parameter_soft_start_time > 0)
            (parameter_soft_start_time)--;
          break;
        case 7:
          if (parameter_soft_stop_time > 0)
            (parameter_soft_stop_time)--;
          break;
        case 8:
          if (parameter_phase_limit != 0)
            (parameter_phase_limit)--;
          break;
        case 9:
          if (parameter_master_slave_offset > 0x28)
            (parameter_master_slave_offset)--;
          break;
        case 10:
          if (parameter_control_method > 0)
            (parameter_control_method)--;
          break;
        case 11:
          if (parameter_start_mode > 0)
            (parameter_start_mode)--;
          break;
        case 12:
          if (parameter_emergency_stop > 0)
            (parameter_emergency_stop)--;
          break;
        case 13:
          if (parameter_feedback_mode > 0)
            (parameter_feedback_mode)--;
          break;
        case 14:
          if (parameter_input_mode > 0)
            (parameter_input_mode)--;
          break;
        case 15:
          if (parameter_start_phase != 0)
            (parameter_start_phase)--;
          break;
        }
      } else { /* key_code==2/0x16：加 */
        switch (item_index) {
        case 0:
          (parameter_control_mode)++;
          if (parameter_control_mode > 2)
            parameter_control_mode = 0;
          break;
        case 6:
          (parameter_soft_start_time)++;
          if (parameter_soft_start_time > UI_PARAMETER_TIME_MAX)
            parameter_soft_start_time = UI_PARAMETER_TIME_MAX;
          break;
        case 7:
          (parameter_soft_stop_time)++;
          if (parameter_soft_stop_time > UI_PARAMETER_TIME_MAX)
            parameter_soft_stop_time = UI_PARAMETER_TIME_MAX;
          break;
        case 8:
          (parameter_phase_limit)++;
          if (parameter_phase_limit > OUTPUT_ANGLE_FULL_DEG)
            parameter_phase_limit = OUTPUT_ANGLE_FULL_DEG;
          break;
        case 9:
          (parameter_master_slave_offset)++;
          if (parameter_master_slave_offset > 0xa0)
            parameter_master_slave_offset = 0xa0;
          break;
        case 10:
          (parameter_control_method)++;
          if (parameter_control_method > 2)
            parameter_control_method = 2;
          break;
        case 11:
          (parameter_start_mode)++;
          if (parameter_start_mode > 1)
            parameter_start_mode = 1;
          break;
        case 12:
          (parameter_emergency_stop)++;
          if (parameter_emergency_stop > 2)
            parameter_emergency_stop = 2;
          break;
        case 13:
          (parameter_feedback_mode)++;
          if (parameter_feedback_mode > 1)
            parameter_feedback_mode = 1;
          break;
        case 14:
          (parameter_input_mode)++;
          if (parameter_input_mode > 1)
            parameter_input_mode = 1;
          break;
        case 15:
          (parameter_start_phase)++;
          if (parameter_start_phase > OUTPUT_ANGLE_FULL_DEG)
            parameter_start_phase = OUTPUT_ANGLE_FULL_DEG;
          break;
        }
      }
    }
  }

  /* 刷新节流：计数值达到 0xFB 时整页重绘当前页，当前项高亮。 */
  if (ui_statistics_timeout_ticks == UI_BLINK_ON_TICKS)
    ui_draw_basic_parameter_page(ui_item_index);

  /* 计数值超过 0x1F4 后回绕；编辑态用空格串擦除当前项数值列。 */
  /* 整页重绘与擦除交替形成闪烁提示，擦除串长度按项目类型选择。 */
  if (ui_statistics_timeout_ticks > UI_BLINK_PERIOD_TICKS) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* 查看态提前返回。 */

    switch (ui_item_index) {
    case 0:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
      break;
    case 1:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_13, 1, 0xb, 0);
      break;
    case 2:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_13, 2, 0xb, 0);
      break;
    case 3:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_13, 3, 0xb, 0);
      break;
    case 4:
      if (parameter_voltage_range >= parameter_voltage_limit)
        display_draw_string(UI_STR_BASIC_EDIT_LABEL_13, 0, 0xb, 0);
      else
        display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
      break;
    case 5:
      if (parameter_current_range >= parameter_current_limit)
        display_draw_string(UI_STR_BASIC_EDIT_LABEL_13, 1, 0xb, 0);
      else
        display_draw_string(UI_STR_BASIC_SHARED_LABEL, 1, 0xb, 0);
      break;
    case 6:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_13, 2, 0xb, 0);
      break;
    case 7:
      display_draw_string(UI_STR_BASIC_EDIT_LABEL_13, 3, 0xb, 0);
      break;
    case 8:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL_ALT, 0, 0xb, 0);
      break;
    case 9:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL_ALT, 1, 0xb, 0);
      break;
    case 10:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 2, 0xb, 0);
      break;
    case 11:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 3, 0xb, 0);
      break;
    case 12:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
      break;
    case 13:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 1, 0xb, 0);
      break;
    case 14:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 2, 0xb, 0);
      break;
    case 15:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL_ALT, 3, 0xb, 0);
      break;
    }
  }

  /* 恒压/恒流模式下软起时间未配置时自动置 1，随后处理编辑空闲超时。 */
  (ui_idle_timeout_ticks)++;
  if (parameter_control_mode < 2 && parameter_soft_start_time == 0)
    parameter_soft_start_time = 1;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}
