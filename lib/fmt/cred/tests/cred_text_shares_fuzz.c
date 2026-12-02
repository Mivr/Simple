#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credpair.h"

enum { RAW_MARK = 0xC0, RAW_HEADER = 2, RAW_TEXT_MAX = CRED_PLAIN_TEXT_MAX + 40, RAW_SECRET_MAX = 1024 };

static credpair g_pair;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool holds_byte(core_str_t text, char wanted) {
    return text.len > 0 && memchr(text.ptr, wanted, text.len) != NULL;
}

static void check_symmetric(core_str_t text, core_str_t secret, bool got) {
    if (text.len <= CRED_PLAIN_TEXT_MAX && secret.len <= CRED_PLAIN_TEXT_MAX && !holds_byte(text, '\\') &&
        !holds_byte(secret, '\\')) {
        require(cred_text_shares(secret, text) == got);
    }
}

static void run_built(const uint8_t *data, size_t size) {
    core_str_t text;
    core_str_t secret;
    bool got;
    credpair_build(&g_pair, data, size);
    text = credpair_text(&g_pair);
    secret = credpair_secret(&g_pair);
    got = cred_text_shares(text, secret);
    require(got == credpair_model_shares(text, secret));
    require(credpair_capture_agrees(&g_pair));
    check_symmetric(text, secret, got);
}

static void run_raw(const uint8_t *data, size_t size) {
    size_t left = size - RAW_HEADER;
    size_t text_len = (size_t)data[1] * RAW_TEXT_MAX / 255u;
    core_str_t text;
    core_str_t secret;
    bool got;
    text_len = text_len < left ? text_len : left;
    text = (core_str_t){(const char *)data + RAW_HEADER, text_len};
    secret = (core_str_t){text.ptr + text_len, left - text_len < RAW_SECRET_MAX ? left - text_len : RAW_SECRET_MAX};
    got = cred_text_shares(text, secret);
    if (text.len > CRED_PLAIN_TEXT_MAX) {
        require(got);
    }
    if (!holds_byte(secret, '\0')) {
        require(got == credpair_model_shares(text, secret));
    }
    check_symmetric(text, secret, got);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size >= RAW_HEADER && (data[0] & RAW_MARK) == RAW_MARK) {
        run_raw(data, size);
        return 0;
    }
    run_built(data, size);
    return 0;
}
