#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/tokencheck/tests/edgefx.h"

enum {
    TOKEN_ROOM = 9000,
    EDIT_BYTES = 4,
    STORE_CHOICES = 3,
    SEEDED_BIT = 4,
    SEED_SHIFT = 3,
    EMAIL_MIN = 3,
    PRINTABLE_FIRST = 0x21,
    PRINTABLE_LAST = 0x7E,
    BYTE_SHIFT = 8
};

typedef enum edit_kind { EDIT_OVERWRITE, EDIT_INSERT, EDIT_DELETE, EDIT_TRUNCATE } edit_kind;

typedef struct seed_row {
    edgefx_token_t token;
    edgetoken_verdict_t verdict;
} seed_row;

static const seed_row seeds[] = {
    {EDGEFX_OK_2048, EDGETOKEN_OK},          {EDGEFX_OK_4096, EDGETOKEN_OK},
    {EDGEFX_OK_AUD_STRING, EDGETOKEN_OK},    {EDGEFX_OK_KID_LONG, EDGETOKEN_OK},
    {EDGEFX_OK_FAR_TIMES, EDGETOKEN_OK},     {EDGEFX_OK_SERVICE, EDGETOKEN_OK},
    {EDGEFX_OK_BOTH, EDGETOKEN_OK},          {EDGEFX_ALG_NONE, EDGETOKEN_E_ALG},
    {EDGEFX_HDR_CRIT, EDGETOKEN_E_SHAPE},    {EDGEFX_FORGED_ATTACKER, EDGETOKEN_E_SIGNATURE},
    {EDGEFX_PAYLOAD_NOT_JSON, EDGETOKEN_E_SHAPE}, {EDGEFX_EMAIL_NUL, EDGETOKEN_E_EMAIL},
    {EDGEFX_SERVICE_DEL, EDGETOKEN_E_EMAIL},
};

static const uint32_t store_sizes[STORE_CHOICES] = {0, 1, EDGEFX_KEY_COUNT};

enum { SEED_COUNT = sizeof seeds / sizeof seeds[0] };

static char g_token[TOKEN_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t inserted(size_t len, size_t where, char byte) {
    if (len == TOKEN_ROOM) {
        return len;
    }
    memmove(g_token + where + 1, g_token + where, len - where);
    g_token[where] = byte;
    return len + 1;
}

static size_t deleted(size_t len, size_t where) {
    if (where >= len) {
        return len;
    }
    memmove(g_token + where, g_token + where + 1, len - where - 1);
    return len - 1;
}

static size_t apply_edit(size_t len, const uint8_t *edit) {
    size_t where = ((size_t)edit[1] << BYTE_SHIFT | edit[2]) % (len + 1);
    edit_kind kind = (edit_kind)(edit[0] % EDIT_BYTES);
    if (kind == EDIT_OVERWRITE && where < len) {
        g_token[where] = (char)edit[3];
    }
    if (kind == EDIT_INSERT) {
        return inserted(len, where, (char)edit[3]);
    }
    if (kind == EDIT_DELETE) {
        return deleted(len, where);
    }
    return kind == EDIT_TRUNCATE && edit[3] == 0 ? where : len;
}

static core_str_t seeded_token(const uint8_t *data, size_t size) {
    core_str_t seed = edgefx_token(seeds[(data[0] >> SEED_SHIFT) % SEED_COUNT].token);
    size_t len = seed.len;
    memcpy(g_token, seed.ptr, len);
    for (size_t index = 1; index + EDIT_BYTES <= size; index += EDIT_BYTES) {
        len = apply_edit(len, data + index);
    }
    return (core_str_t){g_token, len};
}

static core_str_t token_of(const uint8_t *data, size_t size) {
    size_t len = size - 1 < TOKEN_ROOM ? size - 1 : TOKEN_ROOM;
    if ((data[0] & SEEDED_BIT) != 0) {
        return seeded_token(data, size);
    }
    memcpy(g_token, data + 1, len);
    return (core_str_t){g_token, len};
}

static bool is_fixture_token(core_str_t token) {
    for (int index = 0; index < EDGEFX_TOKEN_COUNT; index++) {
        if (core_str_eq(token, edgefx_token((edgefx_token_t)index))) {
            return true;
        }
    }
    return false;
}

static bool printable(const char *text, size_t len) {
    for (size_t index = 0; index < len; index++) {
        unsigned char byte = (unsigned char)text[index];
        if (byte < PRINTABLE_FIRST || byte > PRINTABLE_LAST) {
            return false;
        }
    }
    return true;
}

static void require_identity_sound(const edgetoken_result_t *out) {
    if (out->identity == EDGETOKEN_IDENTITY_EMAIL) {
        require(out->email_len >= EMAIL_MIN && memchr(out->email, '@', out->email_len) != NULL);
        require(out->client_id_len == 0);
        return;
    }
    require(out->identity == EDGETOKEN_IDENTITY_SERVICE && out->email_len == 0);
    require(out->client_id_len > 0 && printable(out->client_id, out->client_id_len));
}

static void require_result_sound(const edgetoken_result_t *out, edgetoken_verdict_t verdict, core_str_t token) {
    require(out->email_len < EDGETOKEN_EMAIL_BYTES && out->email[out->email_len] == 0);
    require(out->client_id_len < EDGETOKEN_CLIENT_ID_BYTES && out->client_id[out->client_id_len] == 0);
    require(out->kid_len <= KEYSET_KID_BYTES && out->kid[out->kid_len] == 0);
    require((out->times & ~(EDGETOKEN_HAS_EXP | EDGETOKEN_HAS_NBF)) == 0);
    if (verdict == EDGETOKEN_OK) {
        require(is_fixture_token(token));
        require_identity_sound(out);
        require(out->kid_len > 0 && (out->times & EDGETOKEN_HAS_EXP) != 0);
        return;
    }
    require(out->email_len == 0 && out->client_id_len == 0 && out->identity == EDGETOKEN_IDENTITY_NONE);
}

static void require_seed_verdict(const uint8_t *data, size_t size, edgetoken_verdict_t verdict) {
    bool unedited = (data[0] & SEEDED_BIT) != 0 && size < 1 + EDIT_BYTES;
    if (unedited && store_sizes[data[0] % STORE_CHOICES] == EDGEFX_KEY_COUNT) {
        require(verdict == seeds[(data[0] >> SEED_SHIFT) % SEED_COUNT].verdict);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t token;
    edgetoken_verdict_t verdict;
    if (size < 1) {
        return 0;
    }
    edgefx_keys()->store.n_keys = store_sizes[data[0] % STORE_CHOICES];
    token = token_of(data, size);
    verdict = edgefx_check(token, EDGEFX_NOW);
    require((unsigned int)verdict <= EDGETOKEN_E_EMAIL && verdict != EDGETOKEN_E_ARG);
    require(verdict != EDGETOKEN_E_CLOCK && verdict != EDGETOKEN_E_INTERNAL);
    require(strcmp(edgetoken_word(verdict), "unknown") != 0 && edgefx_scratch_wiped());
    require_result_sound(edgefx_result(), verdict, token);
    require_seed_verdict(data, size, verdict);
    return 0;
}
