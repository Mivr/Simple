#ifndef LIB_VIEW_ARGDAY_TESTS_KIT_H
#define LIB_VIEW_ARGDAY_TESTS_KIT_H

#include <stdint.h>

#include "lib/view/argday/argday.h"

typedef args_rc (*kit_day_reader)(args_reader *reader, const args_field *field, int32_t *value);
typedef args_rc (*kit_minutes_reader)(args_reader *reader, const args_field *field, uint16_t *value);

args_reader *argday_kit_open(const char *json);
const char *argday_kit_text(void);
const char *kit_member(const char *name, const char *text);
const char *kit_day(kit_day_reader read, const char *json, const args_field *field, int32_t *value);
const char *kit_minutes(kit_minutes_reader read, const char *json, const args_field *field, uint16_t *value);
args_rc kit_last(void);

#endif
