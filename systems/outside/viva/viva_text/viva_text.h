#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_TEXT_VIVA_TEXT_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_TEXT_VIVA_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { VIVA_TEXT_ID_BYTES = 16 };

bool viva_text_digits_u64(core_str_t text, uint64_t *value);
bool viva_text_cents(core_str_t number, int64_t *cents);
bool viva_text_time_utc(core_str_t text, int64_t *utc);
size_t viva_text_cut(core_str_t text, size_t cap);
size_t viva_text_clean_copy(core_str_t text, char *out, size_t cap, bool *cut);
bool viva_text_uuid(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]);
bool viva_text_account_id(core_str_t text, uint8_t account[VIVA_TEXT_ID_BYTES]);

#endif
