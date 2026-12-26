/* 人机界面页面处理函数与共享辅助接口（模块内部使用）。 */
#ifndef FIRMWARE_APP_UI_PAGES_INTERNAL_H
#define FIRMWARE_APP_UI_PAGES_INTERNAL_H

#include "common/types.h"

void ui_delay_for_password_feedback(void);
void ui_page_authentication(key_code_t key_code);
void ui_page_basic_parameter_edit(key_code_t key_code);
void ui_page_basic_parameters(key_code_t key_code);
void ui_page_calibration_active(key_code_t key_code);
void ui_page_calibration_menu(key_code_t key_code);
void ui_page_calibration_result(key_code_t key_code);
void ui_page_communication(key_code_t key_code);
void ui_page_language(key_code_t key_code);
void ui_page_main(key_code_t key_code);
void ui_page_manual_balance(key_code_t key_code);
void ui_page_phase_calibration(key_code_t key_code);
void ui_page_pid(key_code_t key_code);
void ui_page_protection(key_code_t key_code);
void ui_page_runtime_clear(key_code_t key_code);
void ui_page_runtime_hours(key_code_t key_code);
void ui_page_runtime_query(key_code_t key_code);
void ui_page_status_monitor(key_code_t key_code);
void ui_page_version(key_code_t key_code);

#endif /* FIRMWARE_APP_UI_PAGES_INTERNAL_H */
