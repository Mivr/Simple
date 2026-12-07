#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"
#include "systems/club/access/keywire/keywire.h"

enum { ARENA_ROOM = sizeof(keyset_store_t) + KEYSET_SCRATCH_BYTES + 64, STARTED_UTC = 1764964800, FILL = 0x5A, MODULUS_SHIFT = 2 };

typedef struct keyset_side_t {
    keyset_store_t store;
    keyset_doc_stats_t stats;
    _Alignas(16) uint8_t scratch[KEYSET_SCRATCH_BYTES];
} keyset_side_t;

typedef struct keywire_side_t {
    keywire_store_t store;
    keywire_doc_stats_t stats;
    _Alignas(16) uint8_t scratch[KEYWIRE_SCRATCH_BYTES];
} keywire_side_t;

static keyset_side_t g_new;
static keywire_side_t g_old;
static keyset_session_t g_new_session;
static keywire_session_t g_old_session;
static _Alignas(64) unsigned char g_new_arena[ARENA_ROOM];
static _Alignas(64) unsigned char g_old_arena[ARENA_ROOM];
static bool g_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void require_docs_agree(core_str_t body) {
    keyset_doc_rc_t new_result;
    keywire_doc_rc_t old_result;
    memset(&g_new, FILL, sizeof g_new);
    memset(&g_old, FILL, sizeof g_old);
    new_result = keyset_parse_doc(body, (keyset_scratch_t){g_new.scratch, sizeof g_new.scratch}, &g_new.store,
                                  &g_new.stats);
    old_result = keywire_parse_doc(body, g_old.scratch, sizeof g_old.scratch, &g_old.store, &g_old.stats);
    require((int)new_result == (int)old_result);
    require(sizeof g_new == sizeof g_old && memcmp(&g_new, &g_old, sizeof g_new) == 0);
}

static ptrdiff_t found_at(const void *store, const void *key) {
    return key == NULL ? -1 : (const char *)key - (const char *)store;
}

static void damage_first_record(uint8_t kid_len, uint16_t modulus_len) {
    g_new.store.n_keys = g_old.store.n_keys = 1;
    g_new.store.key[0].kid_len = g_old.store.key[0].kid_len = kid_len;
    g_new.store.key[0].key.n_len = g_old.store.key[0].key.n_len = modulus_len;
}

static void require_finds_agree_or_refuse(const uint8_t *data, size_t size) {
    uint8_t kid_len = data[size - 1];
    uint16_t modulus_len = (uint16_t)(data[0] << MODULUS_SHIFT);
    core_str_t kid = {g_new.store.key[0].kid, kid_len};
    const rs256_key_t *found;
    damage_first_record(kid_len, modulus_len);
    found = keyset_find(&g_new.store, kid);
    if (kid_len <= KEYSET_KID_BYTES && modulus_len <= RS256_MODULUS_MAX_BYTES) {
        require(found_at(&g_new.store, found) == found_at(&g_old.store, keywire_find(&g_old.store, kid)));
    } else {
        require(found == NULL);
    }
}

static void wanted_pair(uint16_t operation, keyset_wanted_t *wanted, club_net_wanted_t *old) {
    keyset_fetch_arg_t arg = {.started_utc = STARTED_UTC};
    memset(wanted, 0, sizeof *wanted);
    memset(old, 0, sizeof *old);
    wanted->operation = operation;
    old->op = operation;
    memcpy(wanted->arg, &arg, sizeof arg);
    memcpy(old->arg, &arg, sizeof arg);
}

static void require_fetches_agree(core_str_t body, uint16_t status, uint16_t operation) {
    keyset_wanted_t wanted;
    club_net_wanted_t old;
    club_commands_t commands = {NULL, NULL};
    uint8_t new_done[KEYSET_DONE_ARG_BYTES];
    uint8_t old_done[CLUB_NET_DONE_ARG_BYTES];
    core_arena_t new_arena;
    core_arena_t old_arena;
    keyset_answer_t answer = {&wanted, body, status};
    wanted_pair(operation, &wanted, &old);
    require(core_arena_init(&new_arena, g_new_arena, sizeof g_new_arena));
    require(core_arena_init(&old_arena, g_old_arena, sizeof g_old_arena));
    require((int)keyset_parse(&g_new_session, &answer, &new_arena, new_done) ==
            (int)keywire_parse(&g_old_session, &old, status, body, &old_arena, &commands, old_done));
    require(memcmp(new_done, old_done, sizeof new_done) == 0);
    require(memcmp(&g_new_session, &g_old_session, sizeof g_new_session) == 0);
}

static void prepare(void) {
    keyset_doc_rc_t expected;
    ksfx_fuzz_prepare();
    memset(&g_new_session, 0, sizeof g_new_session);
    memset(&g_old_session, 0, sizeof g_old_session);
    require_fetches_agree(ksfx_seed(0, &expected), 200, KEYSET_OP_FETCH);
    g_ready = true;
}

static uint16_t status_of(const uint8_t *data, size_t size) {
    static const uint16_t statuses[] = {200, 200, 200, 200, 401, 403, 429, 500};
    return statuses[data[size - 1] % (sizeof statuses / sizeof statuses[0])];
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t doc;
    if (!g_ready) {
        prepare();
    }
    if (size < 1) {
        return 0;
    }
    doc = ksfx_fuzz_document(data, size);
    require_docs_agree(doc);
    require_finds_agree_or_refuse(data, size);
    require_fetches_agree(doc, status_of(data, size), KEYSET_OP_FETCH);
    return 0;
}
