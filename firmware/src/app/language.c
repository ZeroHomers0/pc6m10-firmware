/* 界面语言设置的加载、保存与查询。 */

#include "common/types.h"
#include "drivers/i2c.h"
#include "app/language.h"

static uint8_t current_language;

void ui_language_load(void) {
  uint8_t stored = 0xff;
  i2c_read_reg(&stored, EEPROM_UI_LANGUAGE);
  current_language = (stored == UI_LANGUAGE_ENGLISH) ? UI_LANGUAGE_ENGLISH : UI_LANGUAGE_CHINESE;
}

void ui_language_save(uint8_t language) {
  current_language = (language == UI_LANGUAGE_ENGLISH) ? UI_LANGUAGE_ENGLISH : UI_LANGUAGE_CHINESE;
  i2c_write_reg(current_language, EEPROM_UI_LANGUAGE);
}

uint8_t ui_language_get(void) {
  return current_language;
}
