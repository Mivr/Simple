#ifndef LIB_FMT_CRED_TESTS_CREDIDX_H
#define LIB_FMT_CRED_TESTS_CREDIDX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"

core_str_t credidx_view(const char *text);
void credidx_build(cred_index *table, const char *const *values, size_t count);
void credidx_build_one(cred_index *table, const char *value);
bool credidx_finds(const cred_index *table, const char *text);
bool credidx_all_zero(const void *bytes, size_t length);
bool credidx_holds(const void *bytes, size_t length, core_str_t needle);
uint64_t credidx_next(uint64_t *state);

#endif
