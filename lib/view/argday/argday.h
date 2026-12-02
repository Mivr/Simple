#ifndef LIB_VIEW_ARGDAY_ARGDAY_H
#define LIB_VIEW_ARGDAY_ARGDAY_H

#include <stdint.h>

#include "lib/view/args/args.h"

enum {
    ARGDAY_DAY_1970_FIRST = 0,
    ARGDAY_DAY_1970_LAST = 84005,
    ARGDAY_DAY_2000_FIRST = 10957,
    ARGDAY_DAY_2000_LAST = 47481,
    ARGDAY_CLOCK_HM_LAST = 1439,
    ARGDAY_ARRIVAL_LAST = 5999
};

args_rc argday_day_1970(args_reader *reader, const args_field *field, int32_t *value);
args_rc argday_day_2000(args_reader *reader, const args_field *field, int32_t *value);
args_rc argday_month(args_reader *reader, const args_field *field, int32_t *value);
args_rc argday_month_started(args_reader *reader, const args_field *field, int32_t *value);
args_rc argday_clock_hm(args_reader *reader, const args_field *field, uint16_t *value);
args_rc argday_arrival(args_reader *reader, const args_field *field, uint16_t *value);

#endif
