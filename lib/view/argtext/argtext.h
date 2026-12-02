#ifndef LIB_VIEW_ARGTEXT_ARGTEXT_H
#define LIB_VIEW_ARGTEXT_ARGTEXT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/args/args.h"

enum {
    ARGTEXT_UUID_BYTES = 16,
    ARGTEXT_UUID_TEXT = 36,
    ARGTEXT_PERSON_NAME_MAX = 64,
    ARGTEXT_PERSON_EMAIL_MIN = 3,
    ARGTEXT_PERSON_EMAIL_MAX = 64,
    ARGTEXT_POSITION_NAME_MAX = 24,
    ARGTEXT_PRODUCT_DIGITS_MAX = 10,
    ARGTEXT_WALLET_HEX_TEXT = 32,
    ARGTEXT_WALLET_DECIMAL_MAX = 19,
    ARGTEXT_BANK_REF_MAX = 36,
    ARGTEXT_LANGUAGE_BYTES = 2,
    ARGTEXT_DRIVE_ID_MAX = 64
};

static const uint64_t ARGTEXT_PRODUCT_KEY = 4294967296u;

args_rc argtext_uuid(args_reader *reader, const args_field *field, uint8_t value[ARGTEXT_UUID_BYTES]);
args_rc argtext_printable(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_feedback_line(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_feedback_lines(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_bytes(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_person_name(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_person_email(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_position_name(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_request_id(args_reader *reader, const args_field *field, uint64_t *value);
args_rc argtext_product_id(args_reader *reader, const args_field *field, uint64_t *value);
args_rc argtext_wallet_id(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_bank_ref(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_language(args_reader *reader, const args_field *field, core_str_t *value);
args_rc argtext_drive_id(args_reader *reader, const args_field *field, core_str_t *value);
bool argtext_wallet_id_valid(core_str_t text);

#endif
