#ifndef LIB_VIEW_ARGNUM_ARGNUM_H
#define LIB_VIEW_ARGNUM_ARGNUM_H

#include <stdint.h>

#include "lib/view/args/args.h"

enum {
    ARGNUM_EURO_7_DIGITS = 7,
    ARGNUM_EURO_9_DIGITS = 9,
    ARGNUM_AMOUNT_12_DIGITS = 12,
    ARGNUM_CENTS_9_DIGITS = 9,
    ARGNUM_POS_PRICE_DIGITS = 4,
    ARGNUM_DAILY_HOURS_DIGITS = 1,
    ARGNUM_DECIMALS_MAX = 2,
    ARGNUM_HUNDREDTHS = 100,
    ARGNUM_QUARTER_HUNDREDTHS = 25
};

args_rc argnum_euro_7(args_reader *reader, const args_field *field, int64_t *value);
args_rc argnum_euro_9(args_reader *reader, const args_field *field, int64_t *value);
args_rc argnum_amount_12(args_reader *reader, const args_field *field, int64_t *value);
args_rc argnum_cents_9(args_reader *reader, const args_field *field, int64_t *value);
args_rc argnum_pos_price(args_reader *reader, const args_field *field, int64_t *value);
args_rc argnum_vat_rate(args_reader *reader, const args_field *field, uint16_t *value);
args_rc argnum_daily_hours(args_reader *reader, const args_field *field, uint16_t *value);

#endif
