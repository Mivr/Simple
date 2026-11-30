#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/access/tokencheck/tests/tkfx.h"

enum {
    TOKEN_ROOM = 9000,
    EDIT_BYTES = 4,
    STORE_CHOICES = 3,
    STORE_BOTH = TKFX_KEY_LONG + 1,
    SEEDED_BIT = 4,
    SEED_SHIFT = 3,
    EMAIL_MIN = 3,
    CLIENT_ID_FIRST_BYTE = 0x21,
    CLIENT_ID_LAST_BYTE = 0x7E
};

typedef enum { EDIT_OVERWRITE, EDIT_INSERT, EDIT_DELETE, EDIT_TRUNCATE } edit_t;

typedef struct {
    tkfx_token_t id;
    tokencheck_verdict_t verdict;
} seed_t;

static const seed_t seeds[] = {
    {TKFX_OK_2048, TOKENCHECK_OK},
    {TKFX_OK_4096, TOKENCHECK_OK},
    {TKFX_OK_AUD_STRING, TOKENCHECK_OK},
    {TKFX_OK_KID_LONG, TOKENCHECK_OK},
    {TKFX_OK_FAR_TIMES, TOKENCHECK_OK},
    {TKFX_OK_SERVICE, TOKENCHECK_OK},
    {TKFX_OK_BOTH, TOKENCHECK_OK},
    {TKFX_ALG_NONE, TOKENCHECK_E_ALG},
    {TKFX_HDR_CRIT, TOKENCHECK_E_SHAPE},
    {TKFX_FORGED_ATTACKER, TOKENCHECK_E_SIGNATURE},
    {TKFX_PAYLOAD_NOT_JSON, TOKENCHECK_E_SHAPE},
    {TKFX_EMAIL_NUL, TOKENCHECK_E_EMAIL},
    {TKFX_SERVICE_DEL, TOKENCHECK_E_EMAIL},
};

static const uint32_t store_sizes[STORE_CHOICES] = {0, 1, STORE_BOTH};

enum { N_SEEDS = sizeof seeds / sizeof seeds[0] };

static char g_token[TOKEN_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static size_t apply_edit(size_t len, const uint8_t *edit) {
    size_t at = ((size_t)edit[1] << 8 | edit[2]) % (len + 1);
    switch ((edit_t)(edit[0] % EDIT_BYTES)) {
    case EDIT_OVERWRITE:
        if (at < len) {
            g_token[at] = (char)edit[3];
        }
        return len;
    case EDIT_INSERT:
        if (len == TOKEN_ROOM) {
            return len;
        }
        memmove(g_token + at + 1, g_token + at, len - at);
        g_token[at] = (char)edit[3];
        return len + 1;
    case EDIT_DELETE:
        if (at < len) {
            memmove(g_token + at, g_token + at + 1, len - at - 1);
            return len - 1;
        }
        return len;
    case EDIT_TRUNCATE:
        return edit[3] == 0 ? at : len;
    }
    return len;
}

static core_str_t seeded_token(const uint8_t *data, size_t size) {
    core_str_t seed = tkfx_token(seeds[(data[0] >> SEED_SHIFT) % N_SEEDS].id);
    size_t len = seed.len;
    memcpy(g_token, seed.ptr, len);
    for (size_t at = 1; at + EDIT_BYTES <= size; at += EDIT_BYTES) {
        len = apply_edit(len, data + at);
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

static void pick_store(uint8_t choice) { tkfx_keys()->n_keys = store_sizes[choice % STORE_CHOICES]; }

static bool is_fixture_token(core_str_t token) {
    for (int id = 0; id < TKFX_TOKEN_COUNT; id++) {
        if (core_str_eq(token, tkfx_token((tkfx_token_t)id))) {
            return true;
        }
    }
    return false;
}

static bool printable(const char *text, size_t len) {
    for (size_t at = 0; at < len; at++) {
        unsigned char byte = (unsigned char)text[at];
        if (byte < CLIENT_ID_FIRST_BYTE || byte > CLIENT_ID_LAST_BYTE) {
            return false;
        }
    }
    return true;
}

static void require_identity_sound(const tokencheck_result_t *out) {
    if (out->identity == TOKENCHECK_IDENTITY_EMAIL) {
        require(out->email_len >= EMAIL_MIN && memchr(out->email, '@', out->email_len) != NULL);
        require(out->client_id_len == 0);
        return;
    }
    require(out->identity == TOKENCHECK_IDENTITY_SERVICE && out->email_len == 0);
    require(out->client_id_len > 0 && printable(out->client_id, out->client_id_len));
}

static void require_result_sound(const tokencheck_result_t *out, tokencheck_verdict_t verdict, core_str_t token) {
    require(out->email_len < TOKENCHECK_EMAIL_BYTES && out->email[out->email_len] == 0);
    require(out->client_id_len < TOKENCHECK_CLIENT_ID_BYTES && out->client_id[out->client_id_len] == 0);
    require(out->kid_len <= KEYWIRE_KID_BYTES && out->kid[out->kid_len] == 0);
    require((out->times & ~(TOKENCHECK_HAS_EXP | TOKENCHECK_HAS_NBF)) == 0);
    if (verdict == TOKENCHECK_OK) {
        require(is_fixture_token(token));
        require_identity_sound(out);
        require(out->kid_len > 0 && (out->times & TOKENCHECK_HAS_EXP) != 0);
    } else {
        require(out->email_len == 0 && out->client_id_len == 0 && out->identity == TOKENCHECK_IDENTITY_NONE);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t token;
    tokencheck_verdict_t verdict;
    if (size < 1) {
        return 0;
    }
    pick_store(data[0]);
    token = token_of(data, size);
    verdict = tkfx_check(token, TKFX_NOW);
    require((unsigned int)verdict <= TOKENCHECK_E_EMAIL && verdict != TOKENCHECK_E_ARG);
    require(verdict != TOKENCHECK_E_CLOCK && verdict != TOKENCHECK_E_INTERNAL);
    require(strcmp(tokencheck_word(verdict), "unknown") != 0);
    require(tkfx_scratch_wiped());
    require_result_sound(tkfx_result(), verdict, token);
    if ((data[0] & SEEDED_BIT) != 0 && size < 1 + EDIT_BYTES && store_sizes[data[0] % STORE_CHOICES] == STORE_BOTH) {
        require(verdict == seeds[(data[0] >> SEED_SHIFT) % N_SEEDS].verdict);
    }
    return 0;
}
