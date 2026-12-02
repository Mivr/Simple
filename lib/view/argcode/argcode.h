#ifndef LIB_VIEW_ARGCODE_ARGCODE_H
#define LIB_VIEW_ARGCODE_ARGCODE_H

#include <stdbool.h>

#include "lib/base/core/str.h"
#include "lib/view/args/args.h"

enum {
    ARGCODE_IBAN_MIN = 15,
    ARGCODE_IBAN_MAX = 34,
    ARGCODE_ACCOUNT_TEXT_MAX = 42,
    ARGCODE_MD5_DIGITS = 32,
    ARGCODE_EIK_SHORT = 9,
    ARGCODE_EIK_LONG = 13,
    ARGCODE_VAT_MIN = 4,
    ARGCODE_VAT_MAX = 14,
    ARGCODE_BIC_SHORT = 8,
    ARGCODE_BIC_LONG = 11,
    ARGCODE_DEVICE_CODE_MAX = 16,
    ARGCODE_ACCOUNT_LABEL_MAX = 20,
    ARGCODE_DEVICE_LABEL_MAX = 16,
    ARGCODE_CURRENCY_BYTES = 3
};

args_rc argcode_iban_checked(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_iban_shape(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_compact_account(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_md5(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_eik_shape(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_eik_checked(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_vat(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_bic(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_device_code(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_account_label(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_device_label(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argcode_currency(args_reader *reader, const args_field *field, core_str_t *value);
bool argcode_iban_valid(core_str_t text);
bool argcode_eik_valid(core_str_t text);

#endif
