#ifndef LIB_VIEW_ARGS_TESTS_KIT_H
#define LIB_VIEW_ARGS_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/args/args.h"

args_reader *args_kit_open(const char *json);
const char *args_kit_text(void);
const char *kit_unknown(const char *json, const args_keys *keys);
const char *kit_shown(const char *bytes, size_t len, uint8_t echo);
const char *kit_repeat(const char *piece, size_t times);
const char *kit_join(const char *first, const char *second);
const char *kit_object(const char *key, const char *value);

#endif
