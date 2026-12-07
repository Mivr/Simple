#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"
#include "systems/club/access/keywire/keywire.h"

enum {
    PREFIX_STRIDE = 1,
    EDITS_PER_SEED = 800,
    ARENA_NEED = sizeof(keyset_store_t) + KEYSET_SCRATCH_BYTES,
    ARENA_ROOM = ARENA_NEED + 64,
    SCRATCH_ROOM = 512,
    BYTE_VALUES = 256,
    LONG_TEXT = 300,
    STARTED_UTC = 1764964800,
    FILL = 0x5A,
    DAMAGED_KID_LEN = 200
};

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
static char g_doc[KEYSET_DOC_MAX + 16];
static char g_new_room[SCRATCH_ROOM];
static char g_old_room[SCRATCH_ROOM];
static char g_text[LONG_TEXT + 16];
static uint64_t g_random = 0x9E3779B97F4A7C15ull;

static const char *const g_issuers[] = {"https://club-team.example.com", "", "https://", "https://a", "https://0",
                                        "https://a..b", "http://club-team.example.com", "https://Club.example.com",
                                        "https://club-team.example.com/", "https://club-team.example.com:443",
                                        "https://.example.com", "https://example.com-", "https://ex\xc3\xa4mple.com"};

static const uint16_t g_statuses[] = {0, 200, 201, 204, 304, 401, 403, 404, 429, 500, 503};

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static uint32_t next_random(void) {
    g_random ^= g_random << 13;
    g_random ^= g_random >> 7;
    g_random ^= g_random << 17;
    return (uint32_t)(g_random >> 32);
}

static core_str_t copied(core_str_t text) {
    size_t len = text.len < sizeof g_doc ? text.len : sizeof g_doc;
    if (text.ptr == NULL) {
        return text;
    }
    memcpy(g_doc, text.ptr, len);
    return (core_str_t){g_doc, len};
}

static bool docs_agree(core_str_t body) {
    keyset_doc_rc_t new_result;
    keywire_doc_rc_t old_result;
    memset(&g_new, FILL, sizeof g_new);
    memset(&g_old, FILL, sizeof g_old);
    new_result = keyset_parse_doc(body, (keyset_scratch_t){g_new.scratch, sizeof g_new.scratch}, &g_new.store,
                                  &g_new.stats);
    old_result = keywire_parse_doc(body, g_old.scratch, sizeof g_old.scratch, &g_old.store, &g_old.stats);
    return (int)new_result == (int)old_result && memcmp(&g_new, &g_old, sizeof g_new) == 0;
}

static void t_the_records_have_the_same_layout_as_keywire(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(keyset_key_t), sizeof(keywire_key_t));
    CHECK_EQ_U64(test, offsetof(keyset_key_t, kid), offsetof(keywire_key_t, kid));
    CHECK_EQ_U64(test, offsetof(keyset_key_t, key), offsetof(keywire_key_t, key));
    CHECK_EQ_U64(test, sizeof(keyset_store_t), sizeof(keywire_store_t));
    CHECK_EQ_U64(test, offsetof(keyset_store_t, fetched_utc), offsetof(keywire_store_t, fetched_utc));
    CHECK_EQ_U64(test, offsetof(keyset_store_t, key), offsetof(keywire_store_t, key));
    CHECK_EQ_U64(test, sizeof(keyset_side_t), sizeof(keywire_side_t));
    CHECK_EQ_U64(test, sizeof(keyset_done_t), sizeof(keywire_done_t));
    CHECK_EQ_U64(test, KEYSET_DONE_ARG_BYTES, CLUB_NET_DONE_ARG_BYTES);
    CHECK_EQ_U64(test, KEYSET_ARG_BYTES, CLUB_NET_ARG_BYTES);
    CHECK_EQ_U64(test, KEYSET_SCRATCH_BYTES, KEYWIRE_SCRATCH_BYTES);
    CHECK_EQ_U64(test, KEYSET_DOC_MAX, KEYWIRE_DOC_MAX);
}

static void t_the_codes_have_the_same_numbers_as_keywire(ctest_t *test) {
    CHECK_EQ_I64(test, KEYSET_E_ARG, KEYWIRE_E_ARG);
    CHECK_EQ_I64(test, KEYSET_E_TOO_LARGE, KEYWIRE_E_TOO_LARGE);
    CHECK_EQ_I64(test, KEYSET_E_JSON, KEYWIRE_E_JSON);
    CHECK_EQ_I64(test, KEYSET_E_SHAPE, KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(test, KEYSET_E_DUPLICATE_KID, KEYWIRE_E_DUPLICATE_KID);
    CHECK_EQ_I64(test, KEYSET_E_NO_KEYS, KEYWIRE_E_NO_KEYS);
    CHECK_EQ_I64(test, KEYSET_NET_OK, CLUB_NET_OK);
    CHECK_EQ_I64(test, KEYSET_NET_REFUSED, CLUB_NET_REFUSED);
    CHECK_EQ_I64(test, KEYSET_NET_UNREACHABLE, CLUB_NET_UNREACHABLE);
    CHECK_EQ_I64(test, KEYSET_NET_TIMEOUT, CLUB_NET_TIMEOUT);
    CHECK_EQ_I64(test, KEYSET_NET_BAD_ANSWER, CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(test, KEYSET_NET_TOO_LARGE, CLUB_NET_TOO_LARGE);
    CHECK_EQ_I64(test, KEYSET_NET_UNAUTHORIZED, CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_I64(test, KEYSET_NET_LIMITED, CLUB_NET_LIMITED);
    CHECK_EQ_I64(test, KEYSET_NET_NOT_CONFIGURED, CLUB_NET_NOT_CONFIGURED);
}

static void t_every_seed_gives_the_same_result_stats_store_and_scratch(ctest_t *test) {
    for (size_t which = 0; which < KSFX_SEEDS; which++) {
        keyset_doc_rc_t expected;
        core_str_t seed = copied(ksfx_seed(which, &expected));
        CHECK(test, docs_agree(seed));
        CHECK_EQ_I64(test, keyset_parse_doc(seed, (keyset_scratch_t){g_new.scratch, sizeof g_new.scratch},
                                            &g_new.store, &g_new.stats),
                     expected);
    }
}

static void t_prefixes_of_every_seed_give_the_same_outputs(ctest_t *test) {
    size_t disagreements = 0;
    for (size_t which = 0; which < KSFX_SEEDS; which++) {
        keyset_doc_rc_t expected;
        core_str_t seed = copied(ksfx_seed(which, &expected));
        for (size_t len = 0; len <= seed.len; len += PREFIX_STRIDE) {
            disagreements += docs_agree((core_str_t){seed.ptr, len}) ? 0 : 1;
        }
    }
    CHECK_EQ_U64(test, disagreements, 0);
}

static void edit_once(core_str_t seed) {
    static const char bytes[] = "{}[]\":,\\ 0aAeEnkRS\x80\xc3";
    size_t index = next_random() % (seed.len + 1);
    if (index < seed.len) {
        g_doc[index] = bytes[next_random() % (sizeof bytes - 1)];
    }
}

static void t_edited_seeds_give_the_same_outputs(ctest_t *test) {
    size_t disagreements = 0;
    for (size_t which = 0; which < KSFX_SEEDS; which++) {
        for (size_t edit = 0; edit < EDITS_PER_SEED; edit++) {
            keyset_doc_rc_t expected;
            core_str_t seed = copied(ksfx_seed(which, &expected));
            edit_once(seed);
            edit_once(seed);
            disagreements += docs_agree(seed) ? 0 : 1;
        }
    }
    CHECK_EQ_U64(test, disagreements, 0);
}

static void t_bad_arguments_and_limits_give_the_same_results(ctest_t *test) {
    core_str_t example = copied(ksfx_example());
    CHECK(test, docs_agree((core_str_t){NULL, 0}));
    CHECK(test, docs_agree((core_str_t){NULL, 1}));
    CHECK_EQ_I64(test, keyset_parse_doc(example, (keyset_scratch_t){g_new.scratch, KEYSET_SCRATCH_BYTES - 1},
                                        &g_new.store, &g_new.stats),
                 keywire_parse_doc(example, g_old.scratch, KEYWIRE_SCRATCH_BYTES - 1, &g_old.store, &g_old.stats));
    memset(g_doc + example.len, ' ', sizeof g_doc - example.len);
    CHECK(test, docs_agree((core_str_t){g_doc, KEYSET_DOC_MAX}));
    CHECK(test, docs_agree((core_str_t){g_doc, KEYSET_DOC_MAX + 1}));
    CHECK(test, docs_agree(view("{\"keys\":[{\"kty\":\"RSA\"}]}")));
    CHECK(test, docs_agree(view("[{\"keys\":[]}]")));
}

static keyset_wanted_t new_wanted(uint16_t operation) {
    keyset_wanted_t wanted;
    keyset_fetch_arg_t arg = {.started_utc = STARTED_UTC};
    memset(&wanted, 0, sizeof wanted);
    wanted.operation = operation;
    memcpy(wanted.arg, &arg, sizeof arg);
    return wanted;
}

static club_net_wanted_t old_wanted(const keyset_wanted_t *wanted) {
    club_net_wanted_t old;
    memset(&old, 0, sizeof old);
    old.op = wanted->operation;
    memcpy(old.arg, wanted->arg, sizeof old.arg);
    return old;
}

static bool fetches_agree(uint16_t status, core_str_t body, size_t arena_cap, uint16_t operation) {
    keyset_wanted_t wanted = new_wanted(operation);
    club_net_wanted_t old = old_wanted(&wanted);
    keyset_answer_t answer = {&wanted, body, status};
    club_commands_t commands = {NULL, NULL};
    uint8_t new_done[KEYSET_DONE_ARG_BYTES];
    uint8_t old_done[CLUB_NET_DONE_ARG_BYTES];
    core_arena_t new_arena;
    core_arena_t old_arena;
    bool ready = core_arena_init(&new_arena, g_new_arena, arena_cap) && core_arena_init(&old_arena, g_old_arena, arena_cap);
    int new_outcome = (int)keyset_parse(&g_new_session, &answer, &new_arena, new_done);
    int old_outcome = (int)keywire_parse(&g_old_session, &old, status, body, &old_arena, &commands, old_done);
    return ready && new_outcome == old_outcome && memcmp(new_done, old_done, sizeof new_done) == 0 &&
           memcmp(&g_new_session, &g_old_session, sizeof g_new_session) == 0;
}

static void t_the_fetch_parse_gives_the_same_outcome_done_and_session(ctest_t *test) {
    size_t disagreements = 0;
    memset(&g_new_session, 0, sizeof g_new_session);
    memset(&g_old_session, 0, sizeof g_old_session);
    for (size_t which = 0; which < KSFX_SEEDS; which++) {
        keyset_doc_rc_t expected;
        core_str_t seed = copied(ksfx_seed(which, &expected));
        for (size_t status = 0; status < sizeof g_statuses / sizeof g_statuses[0]; status++) {
            disagreements += fetches_agree(g_statuses[status], seed, ARENA_ROOM, KEYSET_OP_FETCH) ? 0 : 1;
        }
        disagreements += fetches_agree(200, seed, ARENA_ROOM, KEYSET_OP_FETCH + 1) ? 0 : 1;
        disagreements += fetches_agree(200, seed, ARENA_NEED - 1, KEYSET_OP_FETCH) ? 0 : 1;
        disagreements += fetches_agree(200, seed, sizeof(keyset_store_t), KEYSET_OP_FETCH) ? 0 : 1;
        disagreements += fetches_agree(200, seed, ARENA_NEED, KEYSET_OP_FETCH) ? 0 : 1;
    }
    CHECK_EQ_U64(test, disagreements, 0);
}

static core_str_t issuer_of(void *ctx, core_str_t key) {
    const char *issuer = ctx;
    if (!core_str_eq(key, view("ACCESS_ISSUER"))) {
        return (core_str_t){NULL, 0};
    }
    return view(issuer);
}

static bool requests_agree(const keyset_request_t *made, const club_request_t *old) {
    return core_str_eq(made->method, old->method) && core_str_eq(made->host, old->host) &&
           core_str_eq(made->path, old->path) && core_str_eq(made->content_type, old->content_type) &&
           core_str_eq(made->authorization, old->authorization) && core_str_eq(made->body, old->body);
}

static bool builds_agree(const char *issuer, uint16_t operation, size_t scratch_cap) {
    keyset_config_t config = {(void *)(uintptr_t)issuer, issuer_of};
    club_config_t old_config = {(void *)(uintptr_t)issuer, issuer_of};
    club_slices_t slices = {NULL, NULL};
    keyset_wanted_t wanted = new_wanted(operation);
    club_net_wanted_t old = old_wanted(&wanted);
    keyset_request_t made;
    club_request_t old_made;
    core_buf_t new_scratch;
    core_buf_t old_scratch;
    bool new_built;
    bool old_built;
    memset(&made, 0, sizeof made);
    memset(&old_made, 0, sizeof old_made);
    memset(g_new_room, FILL, sizeof g_new_room);
    memset(g_old_room, FILL, sizeof g_old_room);
    if (!core_buf_init(&new_scratch, g_new_room, scratch_cap) || !core_buf_init(&old_scratch, g_old_room, scratch_cap)) {
        return scratch_cap == 0;
    }
    new_built = keyset_build(&config, &wanted, &new_scratch, &made);
    old_built = keywire_build(&g_old_session, &old_config, &slices, &old, &old_scratch, &old_made);
    return new_built == old_built && requests_agree(&made, &old_made) &&
           memcmp(g_new_room, g_old_room, sizeof g_new_room) == 0;
}

static void t_the_request_is_built_the_same(ctest_t *test) {
    static const size_t caps[] = {0, 1, 21, 22, 23, SCRATCH_ROOM};
    size_t disagreements = 0;
    for (size_t issuer = 0; issuer < sizeof g_issuers / sizeof g_issuers[0]; issuer++) {
        for (size_t cap = 0; cap < sizeof caps / sizeof caps[0]; cap++) {
            disagreements += builds_agree(g_issuers[issuer], KEYSET_OP_FETCH, caps[cap]) ? 0 : 1;
            disagreements += builds_agree(g_issuers[issuer], 0, caps[cap]) ? 0 : 1;
            disagreements += builds_agree(g_issuers[issuer], KEYSET_OP_FETCH + 1, caps[cap]) ? 0 : 1;
        }
    }
    CHECK_EQ_U64(test, disagreements, 0);
}

static bool hosts_agree(core_str_t issuer) {
    core_str_t new_host = {NULL, 0};
    core_str_t old_host = {NULL, 0};
    bool new_ok = keyset_issuer_host(issuer, &new_host);
    bool old_ok = keywire_issuer_host(issuer, &old_host);
    return new_ok == old_ok && new_host.ptr == old_host.ptr && new_host.len == old_host.len;
}

static void t_issuer_host_and_kid_ok_agree_on_every_byte(ctest_t *test) {
    size_t disagreements = 0;
    for (size_t value = 0; value < BYTE_VALUES; value++) {
        char issuer[] = "https://a?b";
        char kid[] = "a?b";
        issuer[9] = (char)value;
        kid[1] = (char)value;
        disagreements += hosts_agree((core_str_t){issuer, sizeof issuer - 1}) ? 0 : 1;
        disagreements += hosts_agree((core_str_t){issuer, 9}) ? 0 : 1;
        disagreements += keyset_kid_ok((core_str_t){kid, 3}) == keywire_kid_ok((core_str_t){kid, 3}) ? 0 : 1;
        disagreements += keyset_kid_ok((core_str_t){kid + 1, 1}) == keywire_kid_ok((core_str_t){kid + 1, 1}) ? 0 : 1;
    }
    CHECK_EQ_U64(test, disagreements, 0);
}

static void t_issuer_host_and_kid_ok_agree_on_every_length(ctest_t *test) {
    size_t disagreements = 0;
    memcpy(g_text, "https://", 8);
    memset(g_text + 8, 'a', LONG_TEXT);
    for (size_t len = 0; len <= LONG_TEXT; len++) {
        core_str_t text = {g_text, len};
        core_str_t tail = {g_text + 8, len};
        disagreements += hosts_agree(text) ? 0 : 1;
        disagreements += keyset_kid_ok(tail) == keywire_kid_ok(tail) ? 0 : 1;
    }
    disagreements += hosts_agree((core_str_t){NULL, 0}) && hosts_agree((core_str_t){NULL, 3}) ? 0 : 1;
    disagreements += keyset_kid_ok((core_str_t){NULL, 3}) == keywire_kid_ok((core_str_t){NULL, 3}) ? 0 : 1;
    CHECK_EQ_U64(test, disagreements, 0);
    CHECK(test, !keyset_issuer_host(view("https://a"), NULL) && !keywire_issuer_host(view("https://a"), NULL));
}

static ptrdiff_t found_at(const void *store, const void *key) {
    return key == NULL ? -1 : (const char *)key - (const char *)store;
}

static bool finds_agree(core_str_t kid) {
    return found_at(&g_new.store, keyset_find(&g_new.store, kid)) ==
           found_at(&g_old.store, keywire_find(&g_old.store, kid));
}

static void t_find_agrees_on_good_and_damaged_stores(ctest_t *test) {
    static const char *const kids[] = {"5c1f0e7a", "9d22a6b1", "5c1f0e7", "5C1F0E7A", "", "k2048", "other"};
    size_t disagreements = 0;
    for (size_t which = 0; which < KSFX_SEEDS; which++) {
        keyset_doc_rc_t expected;
        CHECK(test, docs_agree(copied(ksfx_seed(which, &expected))));
        for (size_t kid = 0; kid < sizeof kids / sizeof kids[0]; kid++) {
            disagreements += finds_agree(view(kids[kid])) ? 0 : 1;
        }
        g_new.store.n_keys = g_old.store.n_keys = KEYSET_KEYS_CAP + 1;
        disagreements += finds_agree(view("5c1f0e7a")) ? 0 : 1;
    }
    disagreements += finds_agree((core_str_t){NULL, 8}) ? 0 : 1;
    CHECK_EQ_U64(test, disagreements, 0);
    CHECK(test, keyset_find(NULL, view("a")) == NULL && keywire_find(NULL, view("a")) == NULL);
}

static void damage_first_record(uint8_t kid_len, uint16_t modulus_len) {
    g_new.store.n_keys = g_old.store.n_keys = 1;
    g_new.store.key[0].kid_len = g_old.store.key[0].kid_len = kid_len;
    g_new.store.key[0].key.n_len = g_old.store.key[0].key.n_len = modulus_len;
}

static void t_find_agrees_on_every_in_bounds_kid_len_and_modulus_len(ctest_t *test) {
    static const uint16_t modulus_lens[] = {0, 1, 255, 256, 511, RS256_MODULUS_MAX_BYTES};
    size_t disagreements = 0;
    CHECK(test, docs_agree(copied(ksfx_example())));
    for (size_t kid_len = 0; kid_len <= KEYSET_KID_BYTES; kid_len++) {
        for (size_t modulus = 0; modulus < sizeof modulus_lens / sizeof modulus_lens[0]; modulus++) {
            damage_first_record((uint8_t)kid_len, modulus_lens[modulus]);
            disagreements += finds_agree((core_str_t){g_new.store.key[0].kid, kid_len}) ? 0 : 1;
        }
    }
    CHECK_EQ_U64(test, disagreements, 0);
}

static void t_keyset_never_finds_a_record_whose_kid_len_is_past_128(ctest_t *test) {
    core_str_t long_kid = {g_new.store.key[0].kid, DAMAGED_KID_LEN};
    CHECK(test, docs_agree(copied(ksfx_example())));
    damage_first_record(DAMAGED_KID_LEN, g_new.store.key[0].key.n_len);
    CHECK(test, keyset_find(&g_new.store, long_kid) == NULL);
}

static void t_keyset_never_finds_a_record_whose_modulus_len_is_past_512(ctest_t *test) {
    CHECK(test, docs_agree(copied(ksfx_example())));
    damage_first_record(g_new.store.key[0].kid_len, RS256_MODULUS_MAX_BYTES + 1);
    CHECK(test, keyset_find(&g_new.store, view("5c1f0e7a")) == NULL);
}

CTEST_SUITE("keyset_differential",
            {"the_records_have_the_same_layout_as_keywire", t_the_records_have_the_same_layout_as_keywire},
            {"the_codes_have_the_same_numbers_as_keywire", t_the_codes_have_the_same_numbers_as_keywire},
            {"every_seed_gives_the_same_result_stats_store_and_scratch",
             t_every_seed_gives_the_same_result_stats_store_and_scratch},
            {"prefixes_of_every_seed_give_the_same_outputs", t_prefixes_of_every_seed_give_the_same_outputs},
            {"edited_seeds_give_the_same_outputs", t_edited_seeds_give_the_same_outputs},
            {"bad_arguments_and_limits_give_the_same_results", t_bad_arguments_and_limits_give_the_same_results},
            {"the_fetch_parse_gives_the_same_outcome_done_and_session",
             t_the_fetch_parse_gives_the_same_outcome_done_and_session},
            {"the_request_is_built_the_same", t_the_request_is_built_the_same},
            {"issuer_host_and_kid_ok_agree_on_every_byte", t_issuer_host_and_kid_ok_agree_on_every_byte},
            {"issuer_host_and_kid_ok_agree_on_every_length", t_issuer_host_and_kid_ok_agree_on_every_length},
            {"find_agrees_on_good_and_damaged_stores", t_find_agrees_on_good_and_damaged_stores},
            {"find_agrees_on_every_in_bounds_kid_len_and_modulus_len",
             t_find_agrees_on_every_in_bounds_kid_len_and_modulus_len},
            {"keyset_never_finds_a_record_whose_kid_len_is_past_128",
             t_keyset_never_finds_a_record_whose_kid_len_is_past_128},
            {"keyset_never_finds_a_record_whose_modulus_len_is_past_512",
             t_keyset_never_finds_a_record_whose_modulus_len_is_past_512})
