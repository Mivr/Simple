#ifndef TOOLS_PARITY_KEYS_TESTS_KEYFX_H
#define TOOLS_PARITY_KEYS_TESTS_KEYFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/io/rs256/rs256.h"

enum { KEYFX_ROWS_MAX = 64, KEYFX_TEXT_MAX = 512 };

typedef struct keyfx_row_t {
    core_str_t name;
    core_str_t window;
    core_str_t keys;
    core_str_t token;
} keyfx_row_t;

core_str_t keyfx_file(const unsigned char *bytes, size_t length);

bool keyfx_next_line(core_str_t *rest, core_str_t *line);

size_t keyfx_rows(keyfx_row_t *rows, size_t capacity);

const keyfx_row_t *keyfx_row_by_name(const keyfx_row_t *rows, size_t count, core_str_t name);

const keyfx_row_t *keyfx_row(const keyfx_row_t *rows, size_t count, const char *name);

core_str_t keyfx_setting(core_str_t file, const char *name);

bool keyfx_store(keyset_store_t *store, core_str_t document);

const rs256_key_t *keyfx_key_by_kid(const keyfx_row_t *row, const keyset_store_t *store);

rs256_rc_t keyfx_verify(const keyfx_row_t *row, const rs256_key_t *key);

core_str_t keyfx_claim(const keyfx_row_t *row, const char *name);

bool keyfx_has_audience(const keyfx_row_t *row, core_str_t value);

bool keyfx_claim_number(const keyfx_row_t *row, const char *name, int64_t *out);
#endif
