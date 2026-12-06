#ifndef LIB_FMT_CRED_TESTS_CREDPAIR_H
#define LIB_FMT_CRED_TESTS_CREDPAIR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"

enum { CREDPAIR_SECRET_MAX = 640, CREDPAIR_TEXT_MAX = CRED_PLAIN_TEXT_MAX, CREDPAIR_HEADER = 4, CREDPAIR_COPY_MAX = 24 };

typedef struct credpair {
    char secret[CREDPAIR_SECRET_MAX];
    size_t secret_len;
    char text[CREDPAIR_TEXT_MAX];
    size_t text_len;
    bool escaped;
} credpair;

void credpair_build(credpair *pair, const uint8_t *data, size_t size);
core_str_t credpair_secret(const credpair *pair);
core_str_t credpair_text(const credpair *pair);
bool credpair_model_shares(core_str_t text, core_str_t secret);
bool credpair_capture_agrees(const credpair *pair);

#endif
