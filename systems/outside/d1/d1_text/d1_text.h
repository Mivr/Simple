#ifndef SYSTEMS_OUTSIDE_D1_D1_TEXT_D1_TEXT_H
#define SYSTEMS_OUTSIDE_D1_D1_TEXT_D1_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { D1_TEXT_ID_BYTES = 16 };

bool d1_text_time_ms(core_str_t text, int64_t *millis);
bool d1_text_key_ms(core_str_t text, int64_t *millis);
bool d1_text_arrival(core_str_t text, uint16_t *minutes);
bool d1_text_uuid(core_str_t text, uint8_t ident[D1_TEXT_ID_BYTES]);
bool d1_text_all_zero(const uint8_t *bytes, size_t count);
uint64_t d1_text_notes_hash(core_str_t notes);
core_str_t d1_text_cut(core_str_t text, size_t most);

#endif
