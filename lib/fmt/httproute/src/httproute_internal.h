#ifndef LIB_FMT_HTTPROUTE_SRC_HTTPROUTE_INTERNAL_H
#define LIB_FMT_HTTPROUTE_SRC_HTTPROUTE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

bool httproute_same_bytes(core_str_t left, core_str_t right);
core_str_t httproute_verb_name(uint8_t verb);
uint8_t httproute_verb_bit(uint8_t verb);

#endif
