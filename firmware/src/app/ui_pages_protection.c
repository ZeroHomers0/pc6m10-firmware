/* 人机界面页面：保护参数、通信参数与相位校准。 */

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

/* 按项目编号绘制保护参数值：数值项显示数值，文字项显示对应枚举。 */
static void ui_draw_protection_parameter_value(uint32_t item_index, uint32_t row,
                                               uint32_t highlight) {
  switch (item_index) {
  case 0:
    if (parameter_overvoltage_limit) {
      display_draw_uint4(parameter_overvoltage_limit, row, 0xb, highlight);
      display_draw_string(UI_STR_UNIT_VOLT, row, 0xf, 0);
    } else
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    break;
  case 1:
    display_draw_uint4(parameter_overvoltage_time, row, 0xb, highlight);
    break;
  case 2:
    if (parameter_undervoltage_limit) {
      display_draw_uint4(parameter_undervoltage_limit, row, 0xb, highlight);
      display_draw_string(UI_STR_UNIT_VOLT, row, 0xf, 0);
    } else
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    break;
  case 3:
    display_draw_uint4(parameter_undervoltage_time, row, 0xb, highlight);
    break;
  case 4:
    if (parameter_if_overload_limit) {
      display_draw_uint4(parameter_if_overload_limit, row, 0xb, highlight);
      display_draw_string(UI_STR_UNIT_AMPERE, row, 0xf, 0);
    } else
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    break;
  case 5:
    display_draw_uint4(parameter_if_overload_time, row, 0xb, highlight);
    break;
  case 6:
    if (parameter_ct_overload_limit) {
      display_draw_uint4(parameter_ct_overload_limit, row, 0xb, highlight);
      display_draw_string(UI_STR_UNIT_AMPERE, row, 0xf, 0);
    } else
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    break;
  case 7:
    display_draw_uint4(parameter_ct_overload_time, row, 0xb, highlight);
    break;
  case 8:
    if (parameter_phase_loss_enable)
      display_draw_string(UI_STR_OPTION_ENABLED, row, 0xb, highlight);
    else
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    break;
  case 9:
    if (parameter_phase_balance >= 0xa) {
      display_draw_uint4(parameter_phase_balance, row, 0xb, highlight);
      display_draw_string(UI_STR_UNIT_DEGREE, row, 0xf, 0);
    } else
      display_draw_string(UI_STR_OPTION_DISABLED, row, 0xb, highlight);
    break;
  }
}

/* 重绘当前页的保护参数项目，当前项高亮显示。 */
static void ui_draw_protection_parameter_page(uint32_t item_index) {

  if (item_index >= 0xc)
    return;
  uint32_t page = item_index >> 2;
  uint32_t start = page << 2;
  uint32_t item_count = (page < 2) ? 4 : 2;
  uint32_t item_offset;
  for (item_offset = 0; item_offset < item_count; item_offset++) {
    uint32_t item = start + item_offset;
    ui_draw_protection_parameter_value(item, item_offset, (item == item_index) ? 1 : 0);
  }
  /* 页 2 仅有两项，剩余行保持空白。 */
  if (page == 2) { /* 页 2 仅有两项，剩余行保持空白。 */
  }
}

/* 绘制通信参数页单项值：本机地址、波特率、校验方式与通讯校验开关。 */
static void ui_draw_communication_parameter_value(uint32_t item_index, uint32_t highlight) {
  switch (item_index) {
  case 0:
    display_draw_uint5(communication_address, 0, 0xb, highlight);
    break;
  case 1:
    display_draw_uint6((int)baud_rate_runtime_table_ptr[baud_rate_index], 1, 0xa, highlight);
    break;
  case 2:
    if (communication_parity == 0)
      display_draw_string(UI_STR_PARITY_EVEN, 2, 0xa, highlight);
    else if (communication_parity == 1)
      display_draw_string(UI_STR_PARITY_ODD, 2, 0xa, highlight);
    else if (communication_parity == 2)
      display_draw_string(UI_STR_PARITY_NONE, 2, 0xa, highlight);
    else if (communication_parity == 3)
      display_draw_string(UI_STR_PARITY_STOP, 2, 0xa, highlight);
    break;
  case 3:
    if (communication_check == 0)
      display_draw_string(UI_STR_OPTION_DISABLED, 3, 0xb, highlight);
    else if (communication_check == 1)
      display_draw_string(UI_STR_OPTION_ENABLED, 3, 0xb, highlight);
    break;
  }
}

/* case5 通讯：整页重绘（4 项单页，高亮当前项） */
static void ui_draw_communication_parameter_page(uint32_t item_index) {
  uint32_t item_offset;
  for (item_offset = 0; item_offset < 4; item_offset++)
    ui_draw_communication_parameter_value(item_offset, (item_offset == item_index) ? 1 : 0);
}

/* 保护参数页面处理。 */
void ui_page_protection(key_code_t key_code) {
  (ui_statistics_timeout_ticks)++;
  /* ---- key_code==1：切换编辑态 ---- */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    ui_statistics_timeout_ticks = (ui_view_mode == 0) ? UI_BLINK_ON_TICKS : UI_BLINK_OFF_TICKS;
  }

  /* ---- key_code==4：保存并退回 参数子菜单(type2 屏) ---- */
  else if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 1;
    parameters_sync_to_eeprom();
    display_clear();
    display_draw_string(UI_STR_STATIC_PAGE_TITLE, 0, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_2, 1, 0, 1);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_3, 2, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_4, 3, 0, 0);
  }

  /* ---- key_code==2/3 且 *ui_view_mode==0：项间导航 (ui_item_index=0..9) + 画页标题 ----
   */
  else if ((key_code == KEY_DOWN || key_code == KEY_UP) && ui_view_mode == 0) {
    ui_idle_timeout_ticks = 0;
    ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
    if (key_code == KEY_UP) {
      (ui_item_index)++;
      if (ui_item_index > 9)
        ui_item_index = 9;
    } else {
      if (ui_item_index > 0)
        (ui_item_index)--;
    }
    /* 画当前项所在页 4 行标题；页2 的 2/3 行用空串占位 */
    if (ui_item_index < 4) {
      display_draw_string(UI_STR_BASIC_RESULT_01, 0, 0, 0);
      display_draw_string(UI_STR_BASIC_RESULT_02, 1, 0, 0);
      display_draw_string(UI_STR_BASIC_RESULT_03, 2, 0, 0);
      display_draw_string(UI_STR_BASIC_RESULT_04, 3, 0, 0);
    } else if (ui_item_index < 8) {
      display_draw_string(UI_STR_PROTECTION_LABEL_01, 0, 0, 0);
      display_draw_string(UI_STR_PROTECTION_LABEL_02, 1, 0, 0);
      display_draw_string(UI_STR_PROTECTION_LABEL_03, 2, 0, 0);
      display_draw_string(UI_STR_PROTECTION_LABEL_04, 3, 0, 0);
    } else if (ui_item_index < 0xc) {

      display_draw_string(UI_STR_PROTECTION_LABEL_05, 0, 0, 0);
      display_draw_string(UI_STR_PROTECTION_LABEL_06, 1, 0, 0);
      display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 2, 0, 0);
      display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 3, 0, 0);
    }
  }

  /* ---- key_code==2/0x16/3/0x21 且 *ui_view_mode==1：修改当前项值 ---- */
  else if ((key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
            key_code == KEY_FAST_DOWN) &&
           ui_view_mode == 1) {
    uint32_t item_index = ui_item_index;
    ui_idle_timeout_ticks = 0;
    /* 增：key_code==2 / key_code == KEY_FAST_UP → uint8_t 项 +1（时间/缺相/三相平衡），word 项
     * +1(2)/+5 */
    if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
      /* uint8_t 项 1/3/5/7 +1 clamp UI_PARAMETER_TIME_MAX；8 +1 clamp 1；9 +1 clamp
       * UI_PHASE_BALANCE_MAX */
      if (item_index == 1) {
        (parameter_overvoltage_time)++;
        if (parameter_overvoltage_time > UI_PARAMETER_TIME_MAX)
          parameter_overvoltage_time = UI_PARAMETER_TIME_MAX;
      } else if (item_index == 3) {
        (parameter_undervoltage_time)++;
        if (parameter_undervoltage_time > UI_PARAMETER_TIME_MAX)
          parameter_undervoltage_time = UI_PARAMETER_TIME_MAX;
      } else if (item_index == 5) {
        (parameter_if_overload_time)++;
        if (parameter_if_overload_time > UI_PARAMETER_TIME_MAX)
          parameter_if_overload_time = UI_PARAMETER_TIME_MAX;
      } else if (item_index == 7) {
        (parameter_ct_overload_time)++;
        if (parameter_ct_overload_time > UI_PARAMETER_TIME_MAX)
          parameter_ct_overload_time = UI_PARAMETER_TIME_MAX;
      } else if (item_index == 8) {
        (parameter_phase_loss_enable)++;
        if (parameter_phase_loss_enable > 1)
          parameter_phase_loss_enable = 1;
      } else if (item_index == 9) {
        (parameter_phase_balance)++;
        if (parameter_phase_balance > UI_PHASE_BALANCE_MAX)
          parameter_phase_balance = UI_PHASE_BALANCE_MAX;
      }
      /* word 项 0/2/4/6：key_code==2 +1 / key_code == KEY_FAST_UP +5，上限
       * parameter_voltage_range / parameter_current_range / parameter_transformer_ratio
       */
      if (item_index == 0) {
        parameter_overvoltage_limit += (key_code == KEY_FAST_UP) ? 5 : 1;
        if (parameter_overvoltage_limit > parameter_voltage_range)
          parameter_overvoltage_limit = parameter_voltage_range;
      } else if (item_index == 2) {
        parameter_undervoltage_limit += (key_code == KEY_FAST_UP) ? 5 : 1;
        if (parameter_undervoltage_limit > parameter_voltage_range)
          parameter_undervoltage_limit = parameter_voltage_range;
      } else if (item_index == 4) {
        parameter_if_overload_limit += (key_code == KEY_FAST_UP) ? 5 : 1;
        if (parameter_if_overload_limit > parameter_current_range)
          parameter_if_overload_limit = parameter_current_range;
      } else if (item_index == 6) {
        parameter_ct_overload_limit += (key_code == KEY_FAST_UP) ? 5 : 1;
        if (parameter_ct_overload_limit > parameter_transformer_ratio)
          parameter_ct_overload_limit = parameter_transformer_ratio;
      }
    } else if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
      /* 减：uint8_t 项 1/3/5/7/8 +1... 实为 >0 → -1；item9 下限 0x9 */
      if (item_index == 1) {
        uint8_t current_value = parameter_overvoltage_time;
        if (current_value)
          parameter_overvoltage_time = current_value - 1;
      } else if (item_index == 3) {
        uint8_t current_value = parameter_undervoltage_time;
        if (current_value)
          parameter_undervoltage_time = current_value - 1;
      } else if (item_index == 5) {
        uint8_t current_value = parameter_if_overload_time;
        if (current_value)
          parameter_if_overload_time = current_value - 1;
      } else if (item_index == 7) {
        uint8_t current_value = parameter_ct_overload_time;
        if (current_value)
          parameter_ct_overload_time = current_value - 1;
      } else if (item_index == 8) {
        uint8_t current_value = parameter_phase_loss_enable;
        if (current_value)
          parameter_phase_loss_enable = current_value - 1;
      } else if (item_index == 9) {
        uint8_t current_value = parameter_phase_balance;
        if (current_value > 9)
          parameter_phase_balance = current_value - 1;
      }
      /* 减：word 项 0/2/4/6：key_code==3 若 current_value>0 → -1(下限0)；key_code == KEY_FAST_DOWN
       * 若 current_value<6 先置5，再 -5(下限0) */
      if (item_index == 0) {
        uint32_t current_value = parameter_overvoltage_limit;
        if (key_code == KEY_FAST_DOWN) {
          uint32_t adjusted_value = (current_value < 6) ? 5 : current_value;
          parameter_overvoltage_limit = adjusted_value - 5;
        } else if (current_value)
          parameter_overvoltage_limit = current_value - 1;
      } else if (item_index == 2) {
        uint32_t current_value = parameter_undervoltage_limit;
        if (key_code == KEY_FAST_DOWN) {
          uint32_t adjusted_value = (current_value < 6) ? 5 : current_value;
          parameter_undervoltage_limit = adjusted_value - 5;
        } else if (current_value)
          parameter_undervoltage_limit = current_value - 1;
      } else if (item_index == 4) {
        uint32_t current_value = parameter_if_overload_limit;
        if (key_code == KEY_FAST_DOWN) {
          uint32_t adjusted_value = (current_value < 6) ? 5 : current_value;
          parameter_if_overload_limit = adjusted_value - 5;
        } else if (current_value)
          parameter_if_overload_limit = current_value - 1;
      } else if (item_index == 6) {
        uint32_t current_value = parameter_ct_overload_limit;
        if (key_code == KEY_FAST_DOWN) {
          uint32_t adjusted_value = (current_value < 6) ? 5 : current_value;
          parameter_ct_overload_limit = adjusted_value - 5;
        } else if (current_value)
          parameter_ct_overload_limit = current_value - 1;
      }
    }
    ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
  }

  /* ---- 刷新节流：ui_statistics_timeout_ticks==UI_BLINK_ON_TICKS 时重绘当前页（高亮当前项） ----
   */
  if (ui_statistics_timeout_ticks == UI_BLINK_ON_TICKS)
    ui_draw_protection_parameter_page(ui_item_index);

  /* 计数值超过 0x1F4 后回绕；编辑态用空格串擦除当前项数值列。 */
  /* 整页重绘与擦除交替形成闪烁提示，擦除串长度按项目类型选择。 */
  if (ui_statistics_timeout_ticks > UI_BLINK_PERIOD_TICKS) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* 查看态提前返回。 */
    switch (ui_item_index) {
    case 0:
      if (parameter_overvoltage_limit != 0)
        display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 0, 0xb, 0);
      else
        display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
      break;
    case 1:
      display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 1, 0xb, 0);
      break;
    case 2:
      if (parameter_undervoltage_limit != 0)
        display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 2, 0xb, 0);
      else
        display_draw_string(UI_STR_BASIC_SHARED_LABEL, 2, 0xb, 0);
      break;
    case 3:
      display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 3, 0xb, 0);
      break;
    case 4:
      if (parameter_if_overload_limit != 0)
        display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 0, 0xb, 0);
      else
        display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
      break;
    case 5:
      display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 1, 0xb, 0);
      break;
    case 6:
      if (parameter_ct_overload_limit != 0)
        display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 2, 0xb, 0);
      else
        display_draw_string(UI_STR_BASIC_SHARED_LABEL, 2, 0xb, 0);
      break;
    case 7:
      display_draw_string(UI_STR_PROTECTION_SHARED_LABEL, 3, 0xb, 0);
      break;
    case 8:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
      break;
    case 9:
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 1, 0xb, 0);
      break;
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

/* 通信参数页面处理。 */
void ui_page_communication(key_code_t key_code) {
  (ui_statistics_timeout_ticks)++;
  /* key_code==1：进入/退出编辑模式（ui_view_mode 0<->1） */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    ui_statistics_timeout_ticks = (ui_view_mode == 0) ? UI_BLINK_ON_TICKS : UI_BLINK_OFF_TICKS;
  }
  /* key_code==4：返回基本参数主菜单（ui_screen_id=2/ui_item_index=2），立即写回 EEPROM */
  else if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 2;
    parameters_sync_to_eeprom();
    display_clear();
    display_draw_string(UI_STR_STATIC_PAGE_TITLE, 0, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_2, 1, 0, 0);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_3, 2, 0, 1);
    display_draw_string(UI_STR_STATIC_PAGE_LINE_4, 3, 0, 0);
  }
  /* 导航（ui_view_mode==0，key2/3 上下移，仅 4 项） */
  else if ((key_code == KEY_DOWN || key_code == KEY_UP) && ui_view_mode == 0) {
    ui_idle_timeout_ticks = 0;
    ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
    if (key_code == KEY_UP) {
      (ui_item_index)++;
      if (ui_item_index > 3)
        ui_item_index = 3;
    }
    if (key_code == KEY_DOWN) {
      if (ui_item_index > 0)
        (ui_item_index)--;
    }
    if (ui_item_index < 4) { /* 重绘通讯页标题帧（值列 由刷新块绘制） */
      display_draw_string(UI_STR_COMMUNICATION_LABEL_01, 0, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_02, 1, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_03, 2, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_04, 3, 0, 0);
    }
  }
  /* 编辑 */
  else if ((key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
            key_code == KEY_FAST_DOWN) &&
           ui_view_mode == 1) {
    ui_statistics_timeout_ticks = UI_BLINK_ON_TICKS;
    if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) { /* 增 */
      ui_idle_timeout_ticks = 0;
      if (ui_item_index == 0) {
        if (communication_address >= 0xf6)
          communication_address = 0xf6;
        (communication_address)++;
      }
      if (ui_item_index == 1) {
        if (baud_rate_index >= 7)
          baud_rate_index = 6;
        (baud_rate_index)++;
      }
      if (ui_item_index == 2) {
        (communication_parity)++;
        if (communication_parity > 3)
          communication_parity = 3;
      }
      if (ui_item_index == 3)
        communication_check = 1;
    }
    if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) { /* 减 */
      ui_idle_timeout_ticks = 0;
      if (ui_item_index == 0) {
        if (communication_address > 1)
          (communication_address)--;
      }
      if (ui_item_index == 1) {
        if (baud_rate_index != 0)
          (baud_rate_index)--;
      }
      if (ui_item_index == 2) {
        if (communication_parity > 0)
          (communication_parity)--;
      }
      if (ui_item_index == 3)
        communication_check = 0;
    }
  }

  /* ---- 刷新节流：ui_statistics_timeout_ticks==UI_BLINK_ON_TICKS 时整页重绘（高亮当前项） ---- */
  if (ui_statistics_timeout_ticks == UI_BLINK_ON_TICKS) {
    if (ui_item_index < 4)
      ui_draw_communication_parameter_page(ui_item_index);
  }

  /* ---- 编辑空闲超时：清空当前项所在行（闪烁）后返回主屏 ---- */
  if (ui_statistics_timeout_ticks > UI_BLINK_PERIOD_TICKS) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return;
    if (ui_item_index == 0 || ui_item_index == 4)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 0, 0xb, 0);
    if (ui_item_index == 1 || ui_item_index == 5)
      display_draw_string(UI_STR_RUNTIME_HOURS_SHARED, 1, 0xa, 0);
    if (ui_item_index == 2 || ui_item_index == 6)
      display_draw_string(UI_STR_RUNTIME_HOURS_SHARED, 2, 0xa, 0);
    if (ui_item_index == 3 || ui_item_index == 7)
      display_draw_string(UI_STR_BASIC_SHARED_LABEL, 3, 0xb, 0);
  }
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

/* 相位校准/同步参数校准页面处理。 */
void ui_page_phase_calibration(key_code_t key_code) {
  output_enable_state_byte = 1;
  /* 相位偏移 增/ 减 */
  if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
    ui_idle_timeout_ticks = 0;
    (frequency_adjustment)++;
    if (frequency_adjustment > 0x2b0)
      frequency_adjustment = 0x2b0;
    display_draw_offset(frequency_adjustment, 2, 7, 1);
  }
  if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
    ui_idle_timeout_ticks = 0;
    if (frequency_adjustment < 0x45)
      frequency_adjustment = 0x45;
    (frequency_adjustment)--;
    display_draw_offset(frequency_adjustment, 2, 7, 1);
  }
  /* 运行状态行：故障时显示 FAULT，停机时显示 RUNNING 或输出禁止状态。 */
  if (output_fault_flags != 0) {
    ui_system_status = 0;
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
    board_outputs_set_safe();
  }
  output_run_stop_preset();
  if (key_code == KEY_BACK) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_BASIC_PARAMETERS;
    ui_item_index = 5;
    display_clear();
    display_draw_string(UI_STR_BASIC_LABEL_05, 0, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_06, 1, 0, 1);
    display_draw_string(UI_STR_BASIC_LABEL_07, 2, 0, 0);
    display_draw_string(UI_STR_BASIC_LABEL_08, 3, 0, 0);
    if (frequency_adjustment != frequency_adjust_shadow) { /* 写回 EEPROM 参数同步。 */
      frequency_adjust_shadow = frequency_adjustment;
      i2c_write_reg((uint16_t)frequency_adjust_shadow >> 8, EEPROM_REG_FREQUENCY_ADJUST);
      i2c_write_reg((uint8_t)frequency_adjust_shadow, EEPROM_REG_FREQUENCY_ADJUST + 1);
    }
    board_outputs_set_safe();
    operation_configuration = 0;
    output_run_stop_preset();
    output_enable_state_byte = 0;
    ui_system_status = 0;
    return;
  }
  /* 超时尾 */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= UI_LONG_IDLE_TIMEOUT_TICKS) {
    ui_idle_timeout_ticks = 0;
    operation_configuration = 0;
    board_outputs_set_safe();
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    output_enable_state_byte = 0;
    ui_system_status = 0;
  }
  return;
}
