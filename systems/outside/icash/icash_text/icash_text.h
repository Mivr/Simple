#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_TEXT_ICASH_TEXT_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_TEXT_ICASH_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

bool icash_text_cents(core_str_t text, int64_t *cents);
bool icash_text_digits(core_str_t text, uint32_t *value);
bool icash_text_next_part(core_str_t *rest, core_str_t *part);
size_t icash_text_cut(core_str_t text, size_t cap);
bool icash_text_copy_cut(core_str_t text, char *target, size_t cap, bool *cut);

#endif
