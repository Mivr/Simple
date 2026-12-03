#include "tools/parity/keys/tests/keyfx.h"

#include <string.h>

#include "lib/fmt/claims/claims.h"
#include "tools/parity/keys/tokens.h"

enum { KEYFX_FIELDS = 4 };

core_str_t keyfx_file(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool keyfx_next_line(core_str_t *rest, core_str_t *line) {
    core_str_t tail;
    if (rest->len == 0) {
        return false;
    }
    if (!core_str_split_once(*rest, (core_str_t){"\n", 1}, line, &tail)) {
        *line = *rest;
        tail = (core_str_t){rest->ptr + rest->len, 0};
    }
    *rest = tail;
    return true;
}

static bool split_row(core_str_t line, keyfx_row_t *row) {
    core_str_t *fields[KEYFX_FIELDS] = {&row->name, &row->window, &row->keys, &row->token};
    core_str_t tail = line;
    for (size_t index = 0; index + 1 < KEYFX_FIELDS; index++) {
        if (!core_str_split_once(tail, (core_str_t){" ", 1}, fields[index], &tail)) {
            return false;
        }
    }
    *fields[KEYFX_FIELDS - 1u] = tail;
    return true;
}

size_t keyfx_rows(keyfx_row_t *rows, size_t capacity) {
    core_str_t rest = keyfx_file(parity_tokens, parity_tokens_len);
    core_str_t line;
    size_t count = 0;
    while (count < capacity && keyfx_next_line(&rest, &line)) {
        if (!split_row(line, &rows[count])) {
            return 0;
        }
        count++;
    }
    return count;
}

const keyfx_row_t *keyfx_row_by_name(const keyfx_row_t *rows, size_t count, core_str_t name) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(rows[index].name, name)) {
            return &rows[index];
        }
    }
    return NULL;
}

const keyfx_row_t *keyfx_row(const keyfx_row_t *rows, size_t count, const char *name) {
    return keyfx_row_by_name(rows, count, core_str_from_cstr(name));
}

core_str_t keyfx_setting(core_str_t file, const char *name) {
    core_str_t line;
    core_str_t key;
    core_str_t value;
    while (keyfx_next_line(&file, &line)) {
        if (core_str_split_once(line, (core_str_t){" ", 1}, &key, &value) && core_str_eq(key, core_str_from_cstr(name))) {
            return value;
        }
    }
    return (core_str_t){NULL, 0};
}

bool keyfx_store(keyset_store_t *store, core_str_t document) {
    static unsigned char scratch[KEYSET_SCRATCH_BYTES];
    keyset_doc_stats_t stats;
    keyset_scratch_t room = {scratch, sizeof scratch};
    return keyset_parse_doc(document, room, store, &stats) == KEYSET_OK && stats.usable == 1u && stats.skipped == 0u;
}

core_str_t keyfx_claim(const keyfx_row_t *row, const char *name) {
    static unsigned char scratch[CLAIMS_SCRATCH_BYTES];
    static char text[KEYFX_TEXT_MAX];
    claims_segment_t segment = strcmp(name, "kid") == 0 ? CLAIMS_HEADER : CLAIMS_PAYLOAD;
    size_t length = 0;
    if (row == NULL) {
        return (core_str_t){NULL, 0};
    }
    if (claims_string(row->token, segment, core_str_from_cstr(name), scratch, sizeof scratch, text, sizeof text,
                      &length) != CLAIMS_OK) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){text, length};
}

bool keyfx_has_audience(const keyfx_row_t *row, core_str_t value) {
    static unsigned char scratch[CLAIMS_SCRATCH_BYTES];
    bool found = false;
    claims_rc_t outcome = claims_has_string(row->token, CLAIMS_PAYLOAD, core_str_from_cstr("aud"), value, scratch,
                                            sizeof scratch, &found);
    return outcome == CLAIMS_OK && found;
}

bool keyfx_claim_number(const keyfx_row_t *row, const char *name, int64_t *out) {
    static unsigned char scratch[CLAIMS_SCRATCH_BYTES];
    return claims_i64(row->token, CLAIMS_PAYLOAD, core_str_from_cstr(name), scratch, sizeof scratch, out) == CLAIMS_OK;
}

const rs256_key_t *keyfx_key_by_kid(const keyfx_row_t *row, const keyset_store_t *store) {
    core_str_t kid = keyfx_claim(row, "kid");
    return kid.ptr == NULL ? NULL : keyset_find(store, kid);
}

rs256_rc_t keyfx_verify(const keyfx_row_t *row, const rs256_key_t *key) {
    static uint64_t work[RS256_WORK_BYTES / sizeof(uint64_t)];
    static uint8_t signature[RS256_MODULUS_MAX_BYTES];
    claims_parts_t parts;
    size_t length = 0;
    size_t used = 0;
    if (key == NULL || claims_split(row->token, &parts) != CLAIMS_OK) {
        return RS256_E_ARG;
    }
    if (claims_decode(parts.signature, signature, sizeof signature, &length) != CLAIMS_OK) {
        return RS256_E_ARG;
    }
    return rs256_verify(key, (const uint8_t *)parts.signed_part.ptr, parts.signed_part.len, signature, length, work,
                        sizeof work, &used);
}
