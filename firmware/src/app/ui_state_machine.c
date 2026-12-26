/* 人机界面状态机：页面导航、编辑、运行/停止控制与故障显示。 */

#include "common/types.h"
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

/* 运行时状态、参数和外设地址统一由 firmware_memory_map.h 提供。 */

/* =============================================================================
 * case3 当前项值渲染 (0x7458-0x7A32 精简)：按项号 item_index 显示其值/枚举到 (row,0xb)。
 * 所有值串地址与枚举宽度均经 原始固件证据校验，禁止臆造。
 * ========================================================================== */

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
  /*原固件：范围≥限值时画限值(列0xb)再补单位(列0xf,highlight=0)，
   * 否则只画 UI_STR_OPTION_DISABLED（0x6038），不画单位。 */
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
    break; /*原固件 LDRB */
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
    break; /*原固件 LDRB */
  }
}

/* =============================================================================
 * case3 整页值渲染 (0x7458-0x7C1A)：ui_statistics_timeout_ticks_ptr 计数到 0xFB 后重绘当前页全部 4
 * 项值， 当前项高亮(highlight=1)、其余正常(highlight=0)。原厂导航/编辑后仅重画标签会把值列清掉，
 * 靠此公共尾部整页重绘恢复——正是"未选中行值被清除"的修复点。
 * ========================================================================== */
static void ui_draw_basic_parameter_page(uint32_t item_index) {
  uint32_t page = item_index >> 2;
  uint32_t item_offset;
  for (item_offset = 0; item_offset < 4; item_offset++)
    ui_draw_basic_parameter_item((page << 2) + item_offset, item_offset,
                                 ((page << 2) + item_offset) == item_index ? 1 : 0);
}

/* =============================================================================
 * case4 单项目值渲染 (0x8252-0x85BE)：按项号 item_index 显示保护参数值+单位到 (row,0xb)。
 * highlight=1 高亮当前项；0 普通。值串/单位地址全部 bin 校验（§13），禁止臆造。
 * ========================================================================== */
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

/* 绘制当前项所在整页（10 项 = 页0:0-3, 页1:4-7, 页2:8-9），高亮当前项 */
static void ui_draw_protection_parameter_page(uint32_t item_index) {
  /*原固件 `cmp #8; blt 0x85C0` + 0x8504 `cmp #0xc; bge 0x85C0`：项号 >= 12 整段跳过 */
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
  /* 页0/1 第 4 行之后若仍有空行则留空对齐（页2 padding 已在 item_count=2 覆盖） */
  if (page == 2) { /* rows 2,3 由标题符串 0x5ba4 已画空格，无需再清 */
  }
}

/* case5 通讯：单行值渲染（item_index=0..3
 * 本机地址/波特率/校验位/通讯校验，row=item_index，highlight=0/1 高亮） */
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

/* case6 密码错/对的延时循环（0x8C5A-0x8C8E 段）：
 * 外层 watchdog_delay_outer_ticks_ptr 计数到 0x2710=10000，内层 watchdog_delay_inner_ticks_ptr
 * 计数到 0x3E8=1000， 每个外层进位喂一次狗（watchdog_feed@0x238）。 */
static void ui_delay_for_password_feedback(void) {
  watchdog_delay_outer_ticks = 0;
  for (;;) {
    watchdog_delay_inner_ticks = 0;
    do {
      (watchdog_delay_inner_ticks)++;
    } while (watchdog_delay_inner_ticks < 0x3e8);
    watchdog_feed();
    (watchdog_delay_outer_ticks)++;
    if (watchdog_delay_outer_ticks >= 0x2710)
      break;
  }
}

/* =============================================================================
 * ui_state_machine_process(0x458C)
 * 流程：entry 公共逻辑（state_entry_ticks_ptr/去抖/故障码/启停/统计）→ ui_screen_id_ptr 分发到各
 * case。 各 case 以顺序 if 级联实现；case 内部按 key_code 分发。
 * ========================================================================== */

static void ui_state_machine_update_entry(key_code_t key_code) {
  /* ================= entry 公共逻辑 (0x458C-0x4B16) ================= */
  (state_entry_ticks)++;
  if (key_code != KEY_NONE) {
    state_entry_ticks = 0;
    lcd_backlight_set(1);
  }
  /* 背光无操作超时：10000 × 2ms ≈20秒（用户定制，原固件 为5000拍）。 */
  if (state_entry_ticks > 10000u) {
    state_entry_ticks = 0;
    lcd_backlight_set(0);
  }

  if (input_debounce_p09() == 1) { /* P0.9 高电平：累计/影子值→EEPROM */
    if (runtime_total_hour != eeprom_shadow_runtime_hours) {
      eeprom_shadow_runtime_hours = runtime_total_hour;
      i2c_write_reg((runtime_total_hour >> 8) & 0xff, 0x97);
      i2c_write_reg(runtime_total_hour & 0xff, 0x98);
    }
    if (runtime_total_minute != eeprom_shadow_runtime_minutes) {
      eeprom_shadow_runtime_minutes = runtime_total_minute;
      i2c_write_reg((runtime_total_minute >> 8) & 0xff, 0x99);
      i2c_write_reg(runtime_total_minute & 0xff, 0x9a);
    }
    if (runtime_persist_counter != runtime_persisted_value) {
      runtime_persisted_value = runtime_persist_counter;
      i2c_write_reg((runtime_persisted_value >> 8) & 0xff, 0x9b);
      i2c_write_reg(runtime_persisted_value & 0xff, 0x9c);
    }
    if (manual_reference_value != eeprom_shadow_edit_value) {
      eeprom_shadow_edit_value = manual_reference_value;
      i2c_write_reg((manual_reference_value >> 8) & 0xff, 0x1d);
      i2c_write_reg(manual_reference_value & 0xff, 0x1e);
    }
  }

  if (output_fault_flags != 0) { /* 故障：置事件码 + 关输出 + 停机 */
    ui_event_code = 0;
    if (output_fault_flags & 0x4)
      ui_event_code = 1;
    if (output_fault_flags & 0x2)
      ui_event_code = 1;
    if (output_fault_flags & 0x1)
      ui_event_code = 1;
    if (output_fault_flags & 0x8)
      ui_event_code = 2;
    if (output_fault_flags & 0x200)
      ui_event_code = 3;
    if (output_fault_flags & 0x40)
      ui_event_code = 4;
    if (output_fault_flags & 0x400)
      ui_event_code = 5;
    if (output_fault_flags & 0x10)
      ui_event_code = 6;
    if (output_fault_flags & 0x20)
      ui_event_code = 7;
    if (output_fault_flags & 0x100)
      ui_event_code = 8;
    if (output_fault_flags & 0x80)
      ui_event_code = 9;
    if (output_fault_flags & 0x4000)
      ui_event_code = 0xa;
    if (output_fault_flags & 0x8000)
      ui_event_code = 0xb;
    if (output_fault_flags & 0x800)
      ui_event_code = 0xc;
    if (output_fault_flags & 0x2000)
      ui_event_code = 0xd;
    if (output_fault_flags & 0x1000)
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
    board_outputs_set_safe(); /* 0xE79A */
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
      if (runtime_current_minute >= 0x3c) {
        runtime_current_minute = 0;
        (runtime_current_hour)++;
      }
      if (runtime_total_minute >= 0x3c) {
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
    /*原固件 `ldr [0x4D1C]; cbnz 0x49EA`：retry 计数非 0 时整块跳过（0x4D1C=状态槽） */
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
    output_fault_flags |= 0x4000;

  (phase_loss_check_interval)++;
  if (phase_loss_check_interval > 0x64) {
    phase_loss_check_interval = 0;
    if (output_eint1_flag == 0 && parameter_phase_loss_enable > 0) {
      (phase_loss_counter_a)++;
      if (phase_loss_counter_a == 5) {
        phase_loss_counter_a = 0;
        output_fault_flags |= 0x1;
      }
    } else {
      phase_loss_counter_a = 0;
      output_fault_flags &= ~0x1;
    }
    if (output_eint2_flag == 0 && parameter_phase_loss_enable > 0) {
      (phase_loss_counter_b)++;
      if (phase_loss_counter_b == 5) {
        phase_loss_counter_b = 0;
        output_fault_flags |= 0x2;
      }
    } else {
      phase_loss_counter_b = 0;
      output_fault_flags &= ~0x2;
    }
    if (output_eint3_flag == 0 && parameter_phase_loss_enable > 0) {
      (phase_loss_counter_c)++;
      if (phase_loss_counter_c == 5) {
        phase_loss_counter_c = 0;
        output_fault_flags |= 0x4;
      }
    } else {
      phase_loss_counter_c = 0;
      output_fault_flags &= ~0x4;
    }
    output_eint1_flag = 0;
    output_eint2_flag = 0;
    output_eint3_flag = 0;
  }
}

static void ui_state_machine_dispatch_pages(key_code_t key_code);

void ui_state_machine_process(key_code_t key_code) {
  ui_state_machine_update_entry(key_code);
  ui_state_machine_dispatch_pages(key_code);
}

static void ui_page_main(key_code_t key_code) {
  /* ---------- case1 运行状态屏 (0x4B16-0x541C) ---------- */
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
    ui_calibration_timeout_ticks = 0x3c;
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
    ui_calibration_timeout_ticks = 0x3c;
    ui_idle_refresh_ticks = 0;
    return;
  }
  if (key_code == KEY_BACK && operation_configuration == 0 && output_fault_flags != 0) {
    ui_screen_id = UI_SCREEN_STATUS_MONITOR;
    ui_statistics_timeout_ticks = 0x1f4;
    ui_item_index = 0;
    ui_idle_timeout_ticks = 0;
    display_clear();
    return;
  }
  (ui_idle_refresh_ticks)++;
  if (ui_idle_refresh_ticks >= 0x15e) {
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
      bsp_gpio_p1_21_set(0); /* 0x4E44：r0=1 → P1.20 置位高；还原分析曾误作 0，已还原 */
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

  /* 0x4CF2 直接跳到 0x4EBC：显示刷新未到 350 tick 时仍须执行输入扫描。
   * 这段不能放在 ui_idle_refresh_ticks_ptr>=0x15e
   * 内，否则复位/急停/operation_configuration_ptr-STOP 只会每 350 次扫描一次。 */
  emergency_stop_debounce = input_debounce_p117();
  if (output_fault_flags != 0) {
    if (emergency_stop_debounce == 2 && parameter_auxiliary_mode == 0) { /* 复位流程 */
      output_fault_flags = 0;
      operation_configuration = 0;
      stop_pending = 1;
      stop_request = 0;
      display_draw_string(UI_STR_RESETTING, 3, 0xa, 0); /*原固件：复位(行3,列0xa) */
      /* 双层延时：watchdog_delay_inner_ticks_ptr 内层
       * 0→0x7d0（do-while），watchdog_delay_outer_ticks_ptr 外层到 0xbb8（0x4EFA-0x4F36） */
      watchdog_delay_outer_ticks = 0;
      for (;;) {
        watchdog_delay_inner_ticks = 0;
        do {
          (watchdog_delay_inner_ticks)++;
        } while (watchdog_delay_inner_ticks < 0x7d0);
        watchdog_feed();
        (watchdog_delay_outer_ticks)++;
        if (watchdog_delay_outer_ticks >= 0xbb8)
          break;
      }
      display_draw_string(UI_STR_RESTARTING, 3, 0xa, 0); /*原固件：重启(行3,列0xa) */
      watchdog_delay_outer_ticks = 0;
      for (;;) {
        watchdog_delay_inner_ticks = 0;
        do {
          (watchdog_delay_inner_ticks)++;
        } while (watchdog_delay_inner_ticks < 0x7d0);
        watchdog_feed();
        (watchdog_delay_outer_ticks)++;
        if (watchdog_delay_outer_ticks >= 0xbb8)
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
  /* parameter_emergency_stop_ptr(状态槽)==1/2：恒压切换/复位设置（逻辑同
   * parameter_auxiliary_mode_ptr==1/2） */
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
  /* 0x52FA：parameter_control_method_ptr 三分支不受 output_fault_flags_ptr 门控——原厂 0x52A2 在
   * output_fault_flags_ptr!=0 时 cbnz 跳到 0x52FA 仍执行三分支，仅 operation_configuration_ptr/STOP
   * 逻辑(0x52A8-0x52F6)被 output_fault_flags_ptr 跳过。 若放回 output_fault_flags_ptr==0
   * 分支内，output_fault_flags_ptr=7(缺相)时首页第一行上下键将永远不执行。 */
  if (parameter_control_method == 0) {
    output_reference_value = frequency_reference;
    /*原固件 cbnz(mode0) / 0x5328 cmp #1;bne 0x5342：mode==2 不重算 target_amplitude */
    if (parameter_control_mode == 0)
      target_amplitude = (frequency_reference * parameter_voltage_range) / 1000;
    else if (parameter_control_mode == 1)
      target_amplitude = (frequency_reference * parameter_current_range) / 1000;
    output_reference_average = target_amplitude;
    output_secondary_reference = target_amplitude;
  } else if (parameter_control_method == 1) {
    output_reference_average = output_secondary_reference;
  } else if (parameter_control_method ==
             2) { /*原固件 cmp #2;bne 0x542C：method>=3 直接跳过手动 ±1 */
    if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
      (manual_reference_value)++;
      if (manual_reference_value > 0x3e8)
        manual_reference_value = 0x3e8;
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
    /*原固件 cbnz(mode0) / 0x53FE cmp #1;bne 0x5418：mode==2 不重算 manual_scaled_output */
    if (parameter_control_mode == 0)
      manual_scaled_output = (manual_reference_value * parameter_voltage_range) / 1000;
    else if (parameter_control_mode == 1)
      manual_scaled_output = (manual_reference_value * parameter_current_range) / 1000;
    output_reference_average = manual_scaled_output; /* 0x541A→0x541E：仅
                        parameter_control_method_ptr==2 覆盖；0/1 走 0x4C1C→0x541C 跳过 */
    output_secondary_reference = manual_scaled_output;
  }
  return;
}

static void ui_page_calibration_menu(key_code_t key_code) {
  /* ---------- caseA 参数密码屏 (0x541C-0x5572) ---------- */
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
  if (ui_idle_refresh_ticks >= 0x1f4) {
    ui_idle_refresh_ticks = 0;
    (ui_calibration_timeout_ticks)--;
    display_draw_number3((uint8_t)ui_calibration_timeout_ticks, 3, 6, 0); /*原固件 LDRB */
    if (ui_calibration_timeout_ticks == 0) {
      ui_screen_id = UI_SCREEN_MAIN_MENU;
      display_show_main_screen();
      return;
    }
  }
  return;
}

static void ui_page_calibration_active(key_code_t key_code) {
  /* ---------- case62 初始密码屏 (0x5572-0x5748) ---------- */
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
  if (ui_idle_refresh_ticks >= 0x1f4) {
    ui_idle_refresh_ticks = 0;
    (ui_calibration_timeout_ticks)--;
    display_draw_number3((uint8_t)ui_calibration_timeout_ticks, 3, 6, 0); /*原固件 LDRB */
    if (ui_calibration_timeout_ticks == 0) {
      ui_screen_id = UI_SCREEN_MAIN_MENU;
      display_show_main_screen();
      return;
    }
  }
  return;
}

static void ui_page_calibration_result(key_code_t key_code) {
  /* ---------- case63 初始参数
   * (0x5748-0x6134)，ui_item_index_ptr=项0-10，ui_view_mode_ptr=0导航/1编辑 ---------- */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    if (ui_view_mode == 0)
      ui_statistics_timeout_ticks = 0xfa;
    else
      ui_statistics_timeout_ticks = 0x1f4;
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
      ui_statistics_timeout_ticks = 0xfa;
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
          if (parameter_start_phase > 0xb4)
            parameter_start_phase = 0xb4;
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
      ui_statistics_timeout_ticks = 0xfa;
    }
  }
  (ui_statistics_timeout_ticks)++;
  if (ui_statistics_timeout_ticks == 0xfb) {
    /* 0x5C82-0x5F72：整页重绘，当前项反显（highlight=1），其余 highlight=0。
     * 行号=项号%4：项0-3→row0-3、项4-7→row0-3、项8-0xa→row0-2。
     * 项0-4=4位数值(display_draw_uint4，地址 状态槽/a0/a8/b0/b8)；
     * 项5=parameter_emergency_stop_ptr、项6=parameter_auxiliary_mode_ptr、项7=parameter_feedback_mode_ptr、项8=parameter_input_mode_ptr、
     * 项9=状态槽、项0xa=起始相位(8位装入 display_draw_number3)。 */
    if (ui_item_index < 4) {
      display_draw_uint4(parameter_current_calibration_a, 0, 0xb, (ui_item_index == 0) ? 1 : 0);
      display_draw_uint4(parameter_current_calibration_b, 1, 0xb, (ui_item_index == 1) ? 1 : 0);
      display_draw_uint4(parameter_current_calibration_c, 2, 0xb, (ui_item_index == 2) ? 1 : 0);
      display_draw_uint4(parameter_field_calibration, 3, 0xb, (ui_item_index == 3) ? 1 : 0);
    } else if (ui_item_index < 8) {
      /* item4=输出电压数值 row0 */
      display_draw_uint4(parameter_voltage_calibration, 0, 0xb, (ui_item_index == 4) ? 1 : 0);
      /* item5=parameter_emergency_stop_ptr row1：0=急停/1=外控/2=限相
       *原固件 `cmp #2; bne 0x5DE0`：只有 0/1/2 画，>=3 不画 */
      if (parameter_emergency_stop == 0)
        display_draw_string(UI_STR_EMERGENCY_STOP_OFF, 1, 0xb, (ui_item_index == 5) ? 1 : 0);
      else if (parameter_emergency_stop == 1)
        display_draw_string(UI_STR_EMERGENCY_STOP_ON, 1, 0xb, (ui_item_index == 5) ? 1 : 0);
      else if (parameter_emergency_stop == 2)
        display_draw_string(UI_STR_EMERGENCY_STOP_AUTO, 1, 0xb, (ui_item_index == 5) ? 1 : 0);
      /* item6=parameter_auxiliary_mode_ptr row2：0=复位/1=外控/2=限相
       *原固件 `cmp #2; bne 0x5E60`：只有 0/1/2 画，>=3 不画 */
      if (parameter_auxiliary_mode == 0)
        display_draw_string(UI_STR_AUXILIARY_MODE_OFF, 2, 0xb, (ui_item_index == 6) ? 1 : 0);
      else if (parameter_auxiliary_mode == 1)
        display_draw_string(UI_STR_EMERGENCY_STOP_ON, 2, 0xb, (ui_item_index == 6) ? 1 : 0);
      else if (parameter_auxiliary_mode == 2)
        display_draw_string(UI_STR_EMERGENCY_STOP_AUTO, 2, 0xb, (ui_item_index == 6) ? 1 : 0);
      /* item7=parameter_feedback_mode_ptr row3：==0→关闭(0x6038)；!=0→检测(0x6040) */
      if (parameter_feedback_mode == 0)
        display_draw_string(UI_STR_OPTION_DISABLED, 3, 0xb, (ui_item_index == 7) ? 1 : 0);
      else
        display_draw_string(UI_STR_FEEDBACK_ON, 3, 0xb, (ui_item_index == 7) ? 1 : 0);
    } else if (ui_item_index < 0xc) {
      /* item8=parameter_input_mode_ptr row0：0=电压/1=电流 */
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
      display_draw_number3((uint8_t)parameter_start_phase, 2, 0xb,
                           (ui_item_index == 0xa) ? 1 : 0); /*原固件 LDRB */
    }
  }
  /* ui_statistics_timeout_ticks_ptr 超 0x1F4 → 回绕为 0；编辑态按 ui_item_index_ptr
   * 用空格串擦除当前项值列 （与 0xFB 整页重绘交替 → 值"反显/消失"闪烁，周期≈501
   * 帧，0x5F74-0x60FE）。 擦除串：0x5B38=4空格(项0-4 数值)、0x6474=5空格(项5-9
   * 文字)、0x647C=3空格(项0xa 3位)。 行号=项号%4。 */
  if (ui_statistics_timeout_ticks > 0x1f4) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* 查看态：本帧提前返回，跳过 ui_idle_timeout_ticks_ptr++ */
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
  /* 编辑空闲超时回主屏（0x6102-0x6132）：ui_idle_timeout_ticks_ptr
   * 每帧累加（非仅擦除帧）；ui_view_mode_ptr==0 帧已提前返回 */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    parameters_sync_to_eeprom();
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  return;
}

static void ui_page_basic_parameters(key_code_t key_code) {
  /* ---------- case2 主菜单页1 (0x6134-0x69D6)，ui_item_index_ptr=选项0-8 ----------
 在原固件 的 item8（手动平衡入口，UP 钳位 >7 不可达）位置新增第 9 项语言选择。 */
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
      ui_statistics_timeout_ticks = 0xfa;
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
      ui_statistics_timeout_ticks = 0xfa;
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
      ui_statistics_timeout_ticks = 0xfa;
    }
    if (ui_item_index == 3) {
      ui_screen_id = UI_SCREEN_RUNTIME_HOURS;
      ui_item_index = 0;
      watchdog_delay_outer_ticks = 0;
      display_clear();
      /*原固件 是 ldr r0,[0x6aa0] 取字面量值 0x4D9C（" 密码:------"），
       * 不是取 0x6aa0 处的指令字节——0x6AA0 处 4 字节=9C 4D 00 00 会只显示"M"。 */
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
      ui_statistics_timeout_ticks = 0xfa;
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
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_basic_parameter_edit(key_code_t key_code) {
  uint32_t item_index = ui_item_index; /* 项号 */

  /* 原汇编公共尾部 0x7446-0x744E 对刷新计数加一。提前执行可保持所有
   * 提前返回/辅助绘制调用下的同一可观察结果；按键分支在下方写入最终值。 */
  (ui_statistics_timeout_ticks)++;

  /* ---- key_code==1：在 查看/编辑 之间切换 ui_view_mode_ptr，并复位修改空闲计时 ---- */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    ui_statistics_timeout_ticks = 0xfb;
    if (ui_view_mode == 1)
      ui_statistics_timeout_ticks = 0x1f5;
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

  /* ---- key_code==2/3 且 *ui_view_mode_ptr==0：项间导航 (ui_item_index_ptr=0..15) ---- */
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
    ui_statistics_timeout_ticks = 0xfb;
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

  /* ---- key_code==2/0x16/3/0x21 且 *ui_view_mode_ptr==1：修改当前项值 ---- */
  else if ((key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
            key_code == KEY_FAST_DOWN) &&
           ui_view_mode == 1) {
    ui_idle_timeout_ticks = 0;
    ui_statistics_timeout_ticks = 0xfb;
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
          if (parameter_soft_start_time > 0xc8)
            parameter_soft_start_time = 0xc8;
          break;
        case 7:
          (parameter_soft_stop_time)++;
          if (parameter_soft_stop_time > 0xc8)
            parameter_soft_stop_time = 0xc8;
          break;
        case 8:
          (parameter_phase_limit)++;
          if (parameter_phase_limit > 0xb4)
            parameter_phase_limit = 0xb4;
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
          break; /*原固件 钳位 */
        case 11:
          (parameter_start_mode)++;
          if (parameter_start_mode > 1)
            parameter_start_mode = 1;
          break; /*原固件 钳位 */
        case 12:
          (parameter_emergency_stop)++;
          if (parameter_emergency_stop > 2)
            parameter_emergency_stop = 2;
          break; /*原固件 钳位 */
        case 13:
          (parameter_feedback_mode)++;
          if (parameter_feedback_mode > 1)
            parameter_feedback_mode = 1;
          break; /*原固件 钳位 */
        case 14:
          (parameter_input_mode)++;
          if (parameter_input_mode > 1)
            parameter_input_mode = 1;
          break; /*原固件 钳位 */
        case 15:
          (parameter_start_phase)++;
          if (parameter_start_phase > 0xb4)
            parameter_start_phase = 0xb4;
          break;
        }
      }
    }
  }

  /* ---- ui_statistics_timeout_ticks_ptr 计数到 0xFB：整页重绘当前页全部 4
   * 项值(当前项高亮)，恢复被标签重绘清掉的值列 ---- */
  if (ui_statistics_timeout_ticks == 0xfb)
    ui_draw_basic_parameter_page(ui_item_index);

  /* ---- ui_statistics_timeout_ticks_ptr 超过 0x1F4：回绕为 0；编辑态按 ui_item_index_ptr
   * 用空格擦除当前项值列 ---- */
  /* 与 0xFB 整页重绘(当前项反显)交替 → 值"反显/消失"闪烁，周期≈501 帧 (0x7A32-0x7BD8)。
   * 空格串：0x6474=5空格(item0/10..14)、0x7068=4空格(item1..7)、0x647C=0x6474+8=3空格(item8/9/15)。
   * item4/5 按 parameter_voltage_range_ptr/parameter_current_range_ptr
   * 是否顶到限位选宽/窄擦除串。 */
  if (ui_statistics_timeout_ticks > 0x1f4) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* 查看态：本帧提前返回(b.adjusted_value 0x4ba8=pop{r4})，跳过
 ui_idle_timeout_ticks_ptr++ */
    /*原固件 每个 case 重新 ldr [ui_item_index_ptr]，不用入口缓存值 */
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

  /* ---- 恒压/恒流(parameter_control_mode_ptr<2)且软起时间 parameter_soft_start_time_ptr
   * 未配置时自动置 1 (0x7BE2-0x7BF4)； 随后编辑空闲超时回到主屏 (0x7BD8-0x7C16) ---- */
  (ui_idle_timeout_ticks)++;
  if (parameter_control_mode < 2 && parameter_soft_start_time == 0)
    parameter_soft_start_time = 1;
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_protection(key_code_t key_code) {
  (ui_statistics_timeout_ticks)++;
  /* ---- key_code==1：切换编辑态 ---- */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    ui_statistics_timeout_ticks = (ui_view_mode == 0) ? 0xfb : 0x1f5;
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

  /* ---- key_code==2/3 且 *ui_view_mode_ptr==0：项间导航 (ui_item_index_ptr=0..9) + 画页标题 ----
   */
  else if ((key_code == KEY_DOWN || key_code == KEY_UP) && ui_view_mode == 0) {
    ui_idle_timeout_ticks = 0;
    ui_statistics_timeout_ticks = 0xfb;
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
      /*原固件: cmp #8 blt 0x7DBA / 0x7D86: cmp #0xc bge 0x7DBA —— 仅 8<=项号<12 画第 3 页 */
      display_draw_string(UI_STR_PROTECTION_LABEL_05, 0, 0, 0);
      display_draw_string(UI_STR_PROTECTION_LABEL_06, 1, 0, 0);
      display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 2, 0, 0);
      display_draw_string(UI_STR_CALIBRATION_RESULT_VALUE_4, 3, 0, 0);
    }
  }

  /* ---- key_code==2/0x16/3/0x21 且 *ui_view_mode_ptr==1：修改当前项值 ---- */
  else if ((key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
            key_code == KEY_FAST_DOWN) &&
           ui_view_mode == 1) {
    uint32_t item_index = ui_item_index;
    ui_idle_timeout_ticks = 0;
    /* 增：key_code==2 / key_code == KEY_FAST_UP → uint8_t 项 +1（时间/缺相/三相平衡），word 项
     * +1(2)/+5(0x16) */
    if (key_code == KEY_DOWN || key_code == KEY_FAST_UP) {
      /* uint8_t 项 1/3/5/7 +1 clamp 0xc8；8 +1 clamp 1；9 +1 clamp 0x3c */
      if (item_index == 1) {
        (parameter_overvoltage_time)++;
        if (parameter_overvoltage_time > 0xc8)
          parameter_overvoltage_time = 0xc8;
      } else if (item_index == 3) {
        (parameter_undervoltage_time)++;
        if (parameter_undervoltage_time > 0xc8)
          parameter_undervoltage_time = 0xc8;
      } else if (item_index == 5) {
        (parameter_if_overload_time)++;
        if (parameter_if_overload_time > 0xc8)
          parameter_if_overload_time = 0xc8;
      } else if (item_index == 7) {
        (parameter_ct_overload_time)++;
        if (parameter_ct_overload_time > 0xc8)
          parameter_ct_overload_time = 0xc8;
      } else if (item_index == 8) {
        (parameter_phase_loss_enable)++;
        if (parameter_phase_loss_enable > 1)
          parameter_phase_loss_enable = 1;
      } else if (item_index == 9) {
        (parameter_phase_balance)++;
        if (parameter_phase_balance > 0x3c)
          parameter_phase_balance = 0x3c;
      }
      /* word 项 0/2/4/6：key_code==2 +1 / key_code == KEY_FAST_UP +5，上限
       * parameter_voltage_range_ptr / parameter_current_range_ptr / parameter_transformer_ratio_ptr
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
    ui_statistics_timeout_ticks = 0xfb;
  }

  /* ---- 刷新节流：ui_statistics_timeout_ticks_ptr==0xfb 时重绘当前页（高亮当前项） ---- */
  if (ui_statistics_timeout_ticks == 0xfb)
    ui_draw_protection_parameter_page(ui_item_index);

  /* ---- ui_statistics_timeout_ticks_ptr 超过 0x1F4：回绕为 0；编辑态按 ui_item_index_ptr
   * 用空格擦除当前项值列 ---- */
  /* 与 0xFB 整页重绘(当前项反显)交替 → 值"反显/消失"闪烁，周期≈501 帧 (0x85C4-0x874E)。
   * 窄串 0x7E6C=4 空格（word 项 0/2/4/6 值≠0、uint8_t 项 1/3/5/7）；
   * 宽串 0x6474=5 空格（word 项值==0、uint8_t 项 8/9）。 */
  if (ui_statistics_timeout_ticks > 0x1f4) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* 查看态：本帧提前返回 */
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
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_communication(key_code_t key_code) {
  (ui_statistics_timeout_ticks)++;
  /* key_code==1：进入/退出编辑模式（ui_view_mode_ptr 0<->1） */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    ui_statistics_timeout_ticks = (ui_view_mode == 0) ? 0xfb : 0x1f5;
  }
  /* key_code==4：返回基本参数主菜单（ui_screen_id_ptr=2/ui_item_index_ptr=2），立即写回 EEPROM */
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
  /* 导航（ui_view_mode_ptr==0，key2/3 上下移，仅 4 项） */
  else if ((key_code == KEY_DOWN || key_code == KEY_UP) && ui_view_mode == 0) {
    ui_idle_timeout_ticks = 0;
    ui_statistics_timeout_ticks = 0xfb;
    if (key_code == KEY_UP) {
      (ui_item_index)++;
      if (ui_item_index > 3)
        ui_item_index = 3;
    }
    if (key_code == KEY_DOWN) {
      if (ui_item_index > 0)
        (ui_item_index)--;
    }
    if (ui_item_index < 4) { /* 重绘通讯页标题帧（值列 0xb/0xa 由刷新块绘制） */
      display_draw_string(UI_STR_COMMUNICATION_LABEL_01, 0, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_02, 1, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_03, 2, 0, 0);
      display_draw_string(UI_STR_COMMUNICATION_LABEL_04, 3, 0, 0);
    }
  }
  /* 编辑（ui_view_mode_ptr==1，key2/0x16 增、key3/0x21 减；uint8_t 项恒 ±1，word 项恒 ±1） */
  else if ((key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
            key_code == KEY_FAST_DOWN) &&
           ui_view_mode == 1) {
    ui_statistics_timeout_ticks = 0xfb;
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

  /* ---- 刷新节流：ui_statistics_timeout_ticks_ptr==0xfb 时整页重绘（高亮当前项） ---- */
  if (ui_statistics_timeout_ticks == 0xfb) {
    if (ui_item_index < 4)
      ui_draw_communication_parameter_page(ui_item_index);
  }

  /* ---- 编辑空闲超时：清空当前项所在行（闪烁）后返回主屏 ---- */
  if (ui_statistics_timeout_ticks > 0x1f4) {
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
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_phase_calibration(key_code_t key_code) {
  output_enable_state_byte = 1;
  /* 相位偏移 增（key3/0x21 上限 0x2b0）/ 减（key2/0x16 下限 0x45） */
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
  /* 运行状态行显示（output_fault_flags_ptr!=0 停机 / operation_configuration_ptr 控制
   * ui_system_status_ptr 0/1/2） */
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
    if (frequency_adjustment != frequency_adjust_shadow) { /* 写 EEPROM reg 0xc9/0xca */
      frequency_adjust_shadow = frequency_adjustment;
      i2c_write_reg((uint16_t)frequency_adjust_shadow >> 8, 0xc9);
      i2c_write_reg((uint8_t)frequency_adjust_shadow, 0xca);
    }
    board_outputs_set_safe();
    operation_configuration = 0;
    output_run_stop_preset();
    output_enable_state_byte = 0;
    ui_system_status = 0;
    return;
  }
  /* 超时尾（0x3a98=15000） */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= 0x3a98) {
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

static void ui_page_runtime_query(key_code_t key_code) {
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
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_version(key_code_t key_code) {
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
  if (ui_idle_timeout_ticks >= 0x3a98) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_manual_balance(key_code_t key_code) {
  output_enable_state_byte = 1;
  /* phase_balance_angle_ptr 增（key2/0x16 上限 0xc7=199）/ 减（key3/0x21 下限 2） */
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
  /* 运行状态行显示（与 case8 相同） */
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
    if (phase_balance_angle != eeprom_shadow_phase_calib) { /* 写 EEPROM reg 0x1c */
      eeprom_shadow_phase_calib = phase_balance_angle;
      i2c_write_reg(eeprom_shadow_phase_calib, 0x1c);
    }
    operation_configuration = 0;
    output_run_stop_preset();
    output_enable_state_byte = 0;
    return;
  }
  /* 超时尾 */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= 0x3a98) {
    ui_idle_timeout_ticks = 0;
    operation_configuration = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    output_enable_state_byte = 0;
  }
  return;
}

static void ui_page_runtime_clear(key_code_t key_code) {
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
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_status_monitor(key_code_t key_code) {
  if (key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    return;
  }
  /* 每 0xfa 次刷新状态行（标题 + 各故障位对应状态串） */
  (ui_statistics_timeout_ticks)++;
  if (ui_statistics_timeout_ticks > 0xfa) {
    ui_statistics_timeout_ticks = 0;
    display_draw_string(UI_STR_STATUS_MONITOR_TITLE, 0, 4, 0);
    if (output_fault_flags == 0) {
      display_draw_string(UI_STR_STATUS_MONITOR_LABEL, 2, 0, 0);
      /*原固件 movs r0,#0; 0xA09E b 0x999C：无故障重绘帧直接返回，跳过本帧 idle 计数 */
      return;
    } else {
      if (output_fault_flags & 0x4)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_1, 2, 0, 0);
      if (output_fault_flags & 0x2)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_1, 2, 0, 0);
      if (output_fault_flags & 0x1)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_1, 2, 0, 0);
      if (output_fault_flags & 0x8)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_2, 2, 0, 0);
      if (output_fault_flags & 0x10)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_3, 2, 0, 0);
      if (output_fault_flags & 0x20)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_4, 2, 0, 0);
      if (output_fault_flags & 0x40)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_5, 2, 0, 0);
      if (output_fault_flags & 0x80)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_6, 2, 0, 0);
      if (output_fault_flags & 0x100)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_7, 2, 0, 0);
      if (output_fault_flags & 0x200)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_8, 2, 0, 0);
      if (output_fault_flags & 0x400)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_9, 2, 0, 0);
      if (output_fault_flags & 0x800)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_10, 2, 0, 0);
      if (output_fault_flags & 0x1000)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_11, 2, 0, 0);
      if (output_fault_flags & 0x4000)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_12, 2, 0, 0);
      if (output_fault_flags & 0x8000)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_13, 2, 0, 0);
      if (output_fault_flags & 0x2000)
        display_draw_string(UI_STR_STATUS_MONITOR_FAULT_14, 2, 0, 0);
    }
  }
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_runtime_hours(key_code_t key_code) {
  if (key_code == KEY_CONFIRM) {
    /* 输入前密码 password_part_b_ptr（状态槽）：逐位校验 password_input_buffer_ptr(状态槽)
     */
    ui_item_index = 0;
    while (ui_item_index < 6) {
      if (password_input_buffer_ptr[ui_item_index] == password_part_b_ptr[ui_item_index]) {
        password_input_buffer_ptr[ui_item_index] = 0;
        (ui_item_index)++;
      } else {
        /* 密码错：显示 '密码错' 标题（0x56dc）+ 延时 3 段 → 回主菜单 4 行 */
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
    /* 密码对：提示 0x8f6c → 延时 → 0x8f78 → 延时 → 0x8f88 → 延时 → 清 EEPROM reg5/6 → 死等 */
    display_clear();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_1, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_2, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_3, 1, 0, 0);
    ui_delay_for_password_feedback();
    ui_language_save(UI_LANGUAGE_CHINESE);
    i2c_write_reg(0, 5);
    i2c_write_reg(0, 6);
    for (;;) {
    } /* 0x8DEE 死等（系统重置进入初始参数） */
  } else if (key_code == KEY_INITIAL_PARAMETER_PASSWORD) {
    /* 初始密码 password_part_c_ptr（状态槽）：校验 password_input_buffer_ptr */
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
    /* 密码对：清 EEPROM reg5/6/7/8 → 死等 */
    display_clear();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_4, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_2, 1, 0, 0);
    ui_delay_for_password_feedback();
    display_draw_string(UI_STR_RUNTIME_HOURS_LABEL_3, 1, 0, 0);
    ui_delay_for_password_feedback();
    ui_language_save(UI_LANGUAGE_CHINESE);
    i2c_write_reg(0, 5);
    i2c_write_reg(0, 6);
    i2c_write_reg(0, 7);
    i2c_write_reg(0, 8);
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
  /* 超时尾（0x1388=5000） */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_pid(key_code_t key_code) {
  (ui_statistics_timeout_ticks)++;
  /* key_code==1 编辑/浏览切换：ui_view_mode_ptr 在 0/1 间翻转，随之调整 O 刷新节奏 */
  if (key_code == KEY_CONFIRM) {
    ui_idle_timeout_ticks = 0;
    (ui_view_mode)++;
    if (ui_view_mode > 1)
      ui_view_mode = 0;
    if (ui_view_mode == 0)
      ui_statistics_timeout_ticks = 0xfb;
    if (ui_view_mode == 1)
      ui_statistics_timeout_ticks = 0x1f5;
  }
  /* key_code==4 回主菜单：当前 PID 模式槽复制到显示缓冲 状态槽/状态槽 */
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
  /* key_code==2/3/0x16/0x21：*ui_view_mode_ptr==1 编辑，否则 (key_code==2/3 && PIDMODE==4) 导航 */
  if (key_code == KEY_DOWN || key_code == KEY_FAST_UP || key_code == KEY_UP ||
      key_code == KEY_FAST_DOWN) {
    if (ui_view_mode == 1) {
      ui_statistics_timeout_ticks = 0xfb;
      /* ---------- 编辑 ---------- */
      ui_idle_timeout_ticks = 0;
      if (key_code == KEY_UP || key_code == KEY_FAST_DOWN) {
        /* 降方向（0x933C-0x94E8） */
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
        /* 升方向（0x94EA-0x960E） */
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
          if (parameter_closed_loop_upper >= 0xfa)
            parameter_closed_loop_upper = 0xfa;
        }
        if (ui_item_index == 5) {
          (parameter_closed_loop_lower)++;
          if (parameter_closed_loop_lower > parameter_closed_loop_upper)
            parameter_closed_loop_lower = parameter_closed_loop_upper;
        }
        if (ui_item_index == 6) {
          (parameter_closed_loop_gain_high)++;
          if (parameter_closed_loop_gain_high >= 0xfa)
            parameter_closed_loop_gain_high = 0xfa;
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
      /* ---------- 导航（0x921E-0x931A）：切换子项页标题 ---------- */
      ui_idle_timeout_ticks = 0;
      ui_statistics_timeout_ticks = 0xfb;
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
  /* ---------- 刷新区（0x9614-0x9984）：ui_statistics_timeout_ticks_ptr 计到 0xfb 时按
   * ui_item_index_ptr 重绘 ---------- */
  if (ui_statistics_timeout_ticks == 0xfb) {
    if (ui_item_index < 4) {
      /* 模式名 row0 col0xb（PIDMODE 1-4 → 0x6af8 基） */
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
      /* P 值 row1（PIDMODE 1-4 槽 = 状态槽/13/15/17） */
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
      /* I 值 row2（PIDMODE 1-4 槽 = 状态槽/14/16/18） */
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
      /* ui_item_index_ptr<4 仅 mode/P/I 三行（PI 控制无 D 槽）。ui_item_index_ptr==3
       * 无值可显，走下行 inv=0 */
      /* （反汇编 cmp *ui_item_index_ptr,#4 / blt 0x994e 确认：ui_item_index_ptr<4 全送
       * <8→0x9984，无 row3 绘制） */
    } else if (ui_item_index < 8) {
      /* 增益子项 row0-3（状态槽-25） */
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
      /* 增益子项 row0（状态槽） */
      if (ui_item_index == 8)
        display_draw_uint4(parameter_closed_loop_gain_low, 0, 0xb, 1);
      else
        display_draw_uint4(parameter_closed_loop_gain_low, 0, 0xb, 0);
    }
  }
  /* ---------- 超时清高亮（0x9984-0x9A56） ---------- */
  if (ui_statistics_timeout_ticks > 0x1f4) {
    ui_statistics_timeout_ticks = 0;
    if (ui_view_mode == 0)
      return; /* b.adjusted_value 0x4ba8 回到 case1 主界面 */
    /* 按 ui_item_index_ptr 清当前行（0x6474 空格，col0xb） */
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
  /* ---------- 超时尾（0x9A56-0x9A82，0xc350=50000） ---------- */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= 0xc350) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_authentication(key_code_t key_code) {
  /* ---- key_code==4 回主菜单（0xA2D0-A2E4） ---- */
  if (key_code == KEY_BACK) {
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
    ui_idle_timeout_ticks = 0;
    return;
  }

  /* ---- key_code==1 且当前停机 → 初始参数屏（0xA2E6-A32C） ---- */
  if (key_code == KEY_CONFIRM && operation_configuration == 0) {
    display_clear();
    ui_screen_id = 0xa;
    ui_item_index = 0;
    ui_idle_timeout_ticks = 0;
    ui_calibration_timeout_ticks = 0x3c;
    ui_idle_refresh_ticks = 0;
    display_draw_string(UI_STR_MAIN_CALIBRATION_LABEL, 1, 0, 0);
    display_draw_string(UI_STR_MAIN_CALIBRATION_VALUE, 3, 7, 0);
    return;
  }

  /* ---- ui_idle_refresh_ticks_ptr 周期刷新 + 继电器/模式切换（0xA32E-A43C） ---- */
  (ui_idle_refresh_ticks)++;
  if (ui_idle_refresh_ticks >= 0x15e) {
    ui_idle_refresh_ticks = 0;
    display_draw_uint4(adc_output_current_a, 0, 9, 0); /* 状态槽 */
    display_draw_uint4(adc_output_current_b, 1, 9, 0); /* 状态槽 */
    display_draw_uint4(adc_output_current_c, 2, 9, 0); /* 状态槽 */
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
      } /* 0xA3B0/B8：parameter_control_mode_ptr!=0 或 ui_control_display_mode_ptr==1 时跳过 */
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

  /* ---- 状态机：复位按键去抖 → 故障停机斜坡 / STOP 段（0xA43C-A708） ---- */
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
        } while (watchdog_delay_inner_ticks < 0x7d0);
        watchdog_feed();
        (watchdog_delay_outer_ticks)++;
        if (watchdog_delay_outer_ticks >= 0xbb8)
          break;
      }
      display_draw_string(UI_STR_RESTARTING, 3, 0xa, 0);
      watchdog_delay_outer_ticks = 0;
      for (;;) {
        watchdog_delay_inner_ticks = 0;
        do {
          (watchdog_delay_inner_ticks)++;
        } while (watchdog_delay_inner_ticks < 0x7d0);
        watchdog_feed();
        (watchdog_delay_outer_ticks)++;
        if (watchdog_delay_outer_ticks >= 0xbb8)
          break;
      }
      for (;;) {
      } /* 0xA50A 故障停机后锁定，等看门狗复位 */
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
  emergency_stop_debounce = input_debounce_p06(); /* 急停去抖覆盖 emergency_stop_debounce_ptr */

  /* ---- 故障/急停/启停逻辑（0xA710-A96C） ---- */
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
      parameter_control_method ==
          0) { /* 0xA85E 块A停机（run_stop_state_ptr==0，无 key_code 要求） */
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

  /* ---- 幅值/频率计算 + 手动调节（0xA96C-AA9A） ---- */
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
      if (manual_reference_value >= 0x3e8)
        manual_reference_value = 0x3e8;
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

  /* ---- 超时尾（0xAA9A，0x1388=5000） ---- */
  (ui_idle_timeout_ticks)++;
  if (ui_idle_timeout_ticks >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
  return;
}

static void ui_page_language(key_code_t key_code) {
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
  if (++(ui_idle_timeout_ticks) >= 0x1388) {
    ui_idle_timeout_ticks = 0;
    ui_screen_id = UI_SCREEN_MAIN_MENU;
    display_show_main_screen();
  }
}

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
    /*原固件 分派链末端 0xA2CE→0xA3CC→0xAA9A：非法屏号仍执行 idle 计数与 0x1388 超时回到主屏，
     * 否则屏幕会永久停在该非法屏号。 */
    (ui_idle_timeout_ticks)++;
    if (ui_idle_timeout_ticks >= 0x1388) {
      ui_idle_timeout_ticks = 0;
      ui_screen_id = UI_SCREEN_MAIN_MENU;
      display_show_main_screen();
    }
    return;
  }
}
