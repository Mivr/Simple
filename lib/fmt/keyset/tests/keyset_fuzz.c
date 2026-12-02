#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"

enum {
    CANARY_BYTES = 32,
    CANARY = 0xC3,
    ARENA_ROOM = sizeof(keyset_store_t) + KEYSET_SCRATCH_BYTES + 64,
    HTTP_OK = 200,
    STARTED_UTC = 1764964800
};

static struct {
    keyset_store_t store;
    uint8_t canary[CANARY_BYTES];
} g_out;

static struct {
    _Alignas(16) uint8_t scratch[KEYSET_SCRATCH_BYTES];
    uint8_t canary[CANARY_BYTES];
} g_work;

static bool g_ready;
static keyset_session_t g_session;
static keyset_session_t g_good_session;
static _Alignas(64) unsigned char g_arena_room[ARENA_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static keyset_wanted_t fetch_wanted(void) {
    keyset_wanted_t wanted;
    keyset_fetch_arg_t arg = {.started_utc = STARTED_UTC};
    memset(&wanted, 0, sizeof wanted);
    wanted.operation = KEYSET_OP_FETCH;
    memcpy(wanted.arg, &arg, sizeof arg);
    return wanted;
}

static keyset_outcome_t parsed_into(keyset_session_t *session, core_str_t doc, uint8_t *done) {
    core_arena_t arena;
    keyset_wanted_t wanted = fetch_wanted();
    keyset_answer_t answer = {&wanted, doc, HTTP_OK};
    require(core_arena_init(&arena, g_arena_room, sizeof g_arena_room));
    return keyset_parse(session, &answer, &arena, done);
}

static void prepare(void) {
    uint8_t done[KEYSET_DONE_ARG_BYTES];
    keyset_doc_rc_t expected;
    ksfx_fuzz_prepare();
    require(parsed_into(&g_good_session, ksfx_seed(0, &expected), done) == KEYSET_NET_OK);
    g_ready = true;
}

static bool canaries_intact(const uint8_t *canary) {
    for (size_t index = 0; index < CANARY_BYTES; index++) {
        if (canary[index] != CANARY) {
            return false;
        }
    }
    return true;
}

static bool kid_unique(const keyset_store_t *store, uint32_t index) {
    const keyset_key_t *key = &store->key[index];
    for (uint32_t before = 0; before < index; before++) {
        const keyset_key_t *earlier = &store->key[before];
        if (earlier->kid_len == key->kid_len && memcmp(earlier->kid, key->kid, earlier->kid_len) == 0) {
            return false;
        }
    }
    return true;
}

static void require_store_sound(const keyset_store_t *store, const keyset_doc_stats_t *stats) {
    require(store->n_keys >= 1 && store->n_keys <= KEYSET_KEYS_CAP && store->n_keys == stats->usable);
    require(store->fetched_utc == 0);
    for (uint32_t index = 0; index < store->n_keys; index++) {
        const keyset_key_t *key = &store->key[index];
        core_str_t kid = {key->kid, key->kid_len};
        require(rs256_key_ok(&key->key));
        require(keyset_kid_ok(kid));
        require(kid_unique(store, index));
        require(keyset_find(store, kid) == &key->key);
    }
}

static keyset_doc_rc_t parse_doc_checked(core_str_t doc) {
    keyset_doc_stats_t stats;
    keyset_doc_rc_t result;
    memset(&g_out, CANARY, sizeof g_out);
    memset(&g_work, CANARY, sizeof g_work);
    result = keyset_parse_doc(doc, (keyset_scratch_t){g_work.scratch, KEYSET_SCRATCH_BYTES}, &g_out.store, &stats);
    require(result >= KEYSET_OK && result <= KEYSET_E_NO_KEYS);
    require(result != KEYSET_E_TOO_LARGE || doc.len > KEYSET_DOC_MAX);
    require(g_out.store.n_keys <= KEYSET_KEYS_CAP);
    require(canaries_intact(g_out.canary) && canaries_intact(g_work.canary));
    if (result == KEYSET_OK) {
        require_store_sound(&g_out.store, &stats);
    }
    return result;
}

static keyset_doc_rc_t doc_rc_of(const uint8_t done_arg[KEYSET_DONE_ARG_BYTES]) {
    keyset_done_t done;
    memcpy(&done, done_arg, sizeof done);
    return (keyset_doc_rc_t)done.doc_rc;
}

static void require_session_follows(core_str_t doc, keyset_doc_rc_t result) {
    uint8_t done[KEYSET_DONE_ARG_BYTES];
    keyset_outcome_t outcome;
    g_session = g_good_session;
    outcome = parsed_into(&g_session, doc, done);
    require((outcome == KEYSET_NET_OK) == (result == KEYSET_OK));
    require(outcome == KEYSET_NET_OK || outcome == KEYSET_NET_BAD_ANSWER);
    if (outcome == KEYSET_NET_OK) {
        require(g_session.store.fetched_utc == STARTED_UTC && g_session.store.n_keys == g_out.store.n_keys);
        require(memcmp(g_session.store.key, g_out.store.key, sizeof g_out.store.key) == 0);
    } else {
        require(memcmp(&g_session, &g_good_session, sizeof g_session) == 0 && doc_rc_of(done) == result);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t doc;
    keyset_doc_rc_t result;
    keyset_doc_rc_t expected;
    if (!g_ready) {
        prepare();
    }
    if (size < 1) {
        return 0;
    }
    doc = ksfx_fuzz_document(data, size);
    result = parse_doc_checked(doc);
    if (ksfx_fuzz_unedited_seed(data, size, &expected)) {
        require(result == expected);
    }
    require_session_follows(doc, result);
    return 0;
}
