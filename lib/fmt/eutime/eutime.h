#ifndef EUTIME_H
#define EUTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { EUTIME_DAY_TEXT_BYTES = 10, EUTIME_NIGHT_STARTS_AT_S = 43200 };

int32_t eutime_offset_s(int64_t utc, int32_t base_offset_s);

int32_t eutime_local_day(int64_t utc, int32_t base_offset_s);

int32_t eutime_night(int64_t utc, int32_t base_offset_s);

int64_t eutime_night_start_utc(int32_t night, int32_t base_offset_s);

int64_t eutime_local_to_utc(int32_t day, int32_t second_of_day, int32_t base_offset_s);

bool eutime_day_from_text(core_str_t text, int32_t *day);

size_t eutime_day_to_text(int32_t day, char *out, size_t cap);

int32_t eutime_month_first(int32_t day);

int32_t eutime_month_next(int32_t month_first);

int32_t eutime_month_days(int32_t month_first);

int32_t eutime_weekday(int32_t day);

int32_t eutime_week_monday(int32_t day);

bool eutime_month_from_text(core_str_t text, int32_t *month_first);

size_t eutime_month_to_text(int32_t month_first, char *out, size_t cap);
#endif
