#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/access/keywire/keywire.h"

core_str_t kwfx_modulus_2048(void);
core_str_t kwfx_modulus_2048_other(void);
core_str_t kwfx_modulus_3072(void);
core_str_t kwfx_modulus_4096(void);
void kwfx_put_key(core_buf_t *b, const char *kid, core_str_t n, const char *rest);
void kwfx_put_rsa_key(core_buf_t *b, const char *kid, core_str_t n);
void kwfx_put(core_buf_t *b, const char *text);
core_buf_t *kwfx_doc(void);
core_str_t kwfx_text(void);
core_str_t kwfx_example(void);

enum {
    DOC_ROOM = 70000,
    SEED_ROOM = 8192,
    N_SEEDS = 4,
    EDIT_BYTES = 4,
    CANARY_BYTES = 32,
    CANARY = 0xC3,
    ARENA_ROOM = sizeof(keywire_store_t) + KEYWIRE_SCRATCH_BYTES + 64,
    HTTP_OK = 200,
    STARTED_UTC = 1764964800
};

typedef enum { EDIT_OVERWRITE, EDIT_INSERT, EDIT_DELETE, EDIT_TRUNCATE } edit_t;

static struct {
    keywire_store_t store;
    uint8_t canary[CANARY_BYTES];
} g_out;

static struct {
    _Alignas(16) uint8_t scratch[KEYWIRE_SCRATCH_BYTES];
    uint8_t canary[CANARY_BYTES];
} g_work;

static char g_seed[N_SEEDS][SEED_ROOM];
static size_t g_seed_len[N_SEEDS];
static keywire_doc_rc_t g_seed_rc[N_SEEDS];
static bool g_ready;
static char g_doc[DOC_ROOM];
static keywire_session_t g_session;
static keywire_session_t g_good_session;
static _Alignas(64) unsigned char g_arena_room[ARENA_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static void keep_seed(int at, core_str_t text, keywire_doc_rc_t rc) {
    require(text.ptr != NULL && text.len <= SEED_ROOM);
    memcpy(g_seed[at], text.ptr, text.len);
    g_seed_len[at] = text.len;
    g_seed_rc[at] = rc;
}

static core_str_t four_sizes_and_extras(void) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"public_certs\":[{\"kid\":\"a\",\"cert\":\"MIIB\\nAA==\"}],");
    kwfx_put(b, "\"keys\":[{\"kty\":\"EC\",\"crv\":\"P-256\"},");
    kwfx_put_rsa_key(b, "k2048", kwfx_modulus_2048());
    kwfx_put(b, ",");
    kwfx_put_key(b, "k3072", kwfx_modulus_3072(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x\":[1,{\"y\":null}]");
    kwfx_put(b, ",");
    kwfx_put_key(b, "k4096", kwfx_modulus_4096(), "\"e\":\"AQAB\",\"kty\":\"RSA\",\"use\":\"sig\"");
    kwfx_put(b, ",");
    kwfx_put_key(b, "other", kwfx_modulus_2048_other(), "\"kty\":\"RSA\",\"e\":\"Aw\",\"alg\":\"RS256\"");
    kwfx_put(b, ",");
    kwfx_put_rsa_key(b, "k2048", kwfx_modulus_4096());
    kwfx_put(b, "]}");
    return kwfx_text();
}

static core_str_t one_key_with_escapes(void) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, " {\"k\\u0065ys\" : [ ");
    kwfx_put_key(b, "k\\/1", kwfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"n2\":-1.5e3,\"w\":true");
    kwfx_put(b, " ] } ");
    return kwfx_text();
}

static core_str_t duplicate_kids(void) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_rsa_key(b, "same", kwfx_modulus_2048());
    kwfx_put(b, ",");
    kwfx_put_rsa_key(b, "same", kwfx_modulus_4096());
    kwfx_put(b, "]}");
    return kwfx_text();
}

static void prepare_seeds(void) {
    core_arena_t arena;
    club_net_wanted_t wanted;
    club_commands_t out = {NULL, NULL};
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    keep_seed(0, kwfx_example(), KEYWIRE_OK);
    keep_seed(1, four_sizes_and_extras(), KEYWIRE_OK);
    keep_seed(2, one_key_with_escapes(), KEYWIRE_OK);
    keep_seed(3, duplicate_kids(), KEYWIRE_E_DUPLICATE_KID);
    memset(&wanted, 0, sizeof wanted);
    wanted.op = KEYWIRE_OP_FETCH;
    require(core_arena_init(&arena, g_arena_room, sizeof g_arena_room));
    require(keywire_parse(&g_good_session, &wanted, HTTP_OK, (core_str_t){g_seed[0], g_seed_len[0]}, &arena, &out,
                          done) == CLUB_NET_OK);
    g_ready = true;
}

static size_t apply_edit(size_t len, const uint8_t *edit) {
    size_t at = ((size_t)edit[1] << 8 | edit[2]) % (len + 1);
    switch ((edit_t)(edit[0] % EDIT_BYTES)) {
    case EDIT_OVERWRITE:
        if (at < len) {
            g_doc[at] = (char)edit[3];
        }
        return len;
    case EDIT_INSERT:
        if (len == DOC_ROOM) {
            return len;
        }
        memmove(g_doc + at + 1, g_doc + at, len - at);
        g_doc[at] = (char)edit[3];
        return len + 1;
    case EDIT_DELETE:
        if (at < len) {
            memmove(g_doc + at, g_doc + at + 1, len - at - 1);
            return len - 1;
        }
        return len;
    case EDIT_TRUNCATE:
        return edit[3] == 0 ? at : len;
    }
    return len;
}

static core_str_t edited_seed(const uint8_t *data, size_t size) {
    int seed = (data[0] >> 1) % N_SEEDS;
    size_t len = g_seed_len[seed];
    memcpy(g_doc, g_seed[seed], len);
    for (size_t at = 1; at + EDIT_BYTES <= size; at += EDIT_BYTES) {
        len = apply_edit(len, data + at);
    }
    return (core_str_t){g_doc, len};
}

static core_str_t document_of(const uint8_t *data, size_t size) {
    size_t len = size - 1 < DOC_ROOM ? size - 1 : DOC_ROOM;
    if ((data[0] & 1) == 1) {
        return edited_seed(data, size);
    }
    memcpy(g_doc, data + 1, len);
    return (core_str_t){g_doc, len};
}

static bool canaries_intact(const uint8_t *canary) {
    for (size_t at = 0; at < CANARY_BYTES; at++) {
        if (canary[at] != CANARY) {
            return false;
        }
    }
    return true;
}

static bool kid_unique(const keywire_store_t *store, uint32_t at) {
    for (uint32_t before = 0; before < at; before++) {
        const keywire_key_t *a = &store->key[before];
        const keywire_key_t *b = &store->key[at];
        if (a->kid_len == b->kid_len && memcmp(a->kid, b->kid, a->kid_len) == 0) {
            return false;
        }
    }
    return true;
}

static void require_store_sound(const keywire_store_t *store, const keywire_doc_stats_t *stats) {
    require(store->n_keys >= 1 && store->n_keys <= KEYWIRE_KEYS_CAP && store->n_keys == stats->usable);
    require(store->fetched_utc == 0);
    for (uint32_t at = 0; at < store->n_keys; at++) {
        const keywire_key_t *key = &store->key[at];
        require(rs256_key_ok(&key->key));
        require(keywire_kid_ok((core_str_t){key->kid, key->kid_len}));
        require(kid_unique(store, at));
        require(keywire_find(store, (core_str_t){key->kid, key->kid_len}) == &key->key);
    }
}

static keywire_doc_rc_t parse_doc_checked(core_str_t doc) {
    keywire_doc_stats_t stats;
    keywire_doc_rc_t rc;
    memset(&g_out, CANARY, sizeof g_out);
    memset(&g_work, CANARY, sizeof g_work);
    rc = keywire_parse_doc(doc, g_work.scratch, KEYWIRE_SCRATCH_BYTES, &g_out.store, &stats);
    require(rc >= KEYWIRE_OK && rc <= KEYWIRE_E_NO_KEYS);
    require(rc != KEYWIRE_E_TOO_LARGE || doc.len > KEYWIRE_DOC_MAX);
    require(g_out.store.n_keys <= KEYWIRE_KEYS_CAP);
    require(canaries_intact(g_out.canary) && canaries_intact(g_work.canary));
    if (rc == KEYWIRE_OK) {
        require_store_sound(&g_out.store, &stats);
    }
    return rc;
}

static keywire_doc_rc_t doc_rc_of(const uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    keywire_done_t done;
    memcpy(&done, done_arg, sizeof done);
    return (keywire_doc_rc_t)done.doc_rc;
}

static void require_session_follows(core_str_t doc, keywire_doc_rc_t rc) {
    core_arena_t arena;
    club_net_wanted_t wanted;
    keywire_fetch_arg_t arg = {.started_utc = STARTED_UTC};
    club_commands_t out = {NULL, NULL};
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    club_net_outcome_t outcome;
    memset(&wanted, 0, sizeof wanted);
    wanted.op = KEYWIRE_OP_FETCH;
    memcpy(wanted.arg, &arg, sizeof arg);
    g_session = g_good_session;
    require(core_arena_init(&arena, g_arena_room, sizeof g_arena_room));
    outcome = keywire_parse(&g_session, &wanted, HTTP_OK, doc, &arena, &out, done);
    require((outcome == CLUB_NET_OK) == (rc == KEYWIRE_OK));
    require(outcome == CLUB_NET_OK || outcome == CLUB_NET_BAD_ANSWER);
    if (outcome == CLUB_NET_OK) {
        require(g_session.store.fetched_utc == STARTED_UTC && g_session.store.n_keys == g_out.store.n_keys);
        require(memcmp(g_session.store.key, g_out.store.key, sizeof g_out.store.key) == 0);
    } else {
        require(memcmp(&g_session, &g_good_session, sizeof g_session) == 0 && doc_rc_of(done) == rc);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t doc;
    keywire_doc_rc_t rc;
    if (!g_ready) {
        prepare_seeds();
    }
    if (size < 1) {
        return 0;
    }
    doc = document_of(data, size);
    rc = parse_doc_checked(doc);
    if ((data[0] & 1) == 1 && size < 1 + EDIT_BYTES) {
        require(rc == g_seed_rc[(data[0] >> 1) % N_SEEDS]);
    }
    require_session_follows(doc, rc);
    return 0;
}
