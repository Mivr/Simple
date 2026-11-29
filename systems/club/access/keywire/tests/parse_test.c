#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keywire/keywire.h"

core_str_t kwfx_modulus_2048(void);
core_str_t kwfx_modulus_4096(void);
void kwfx_put_rsa_key(core_buf_t *b, const char *kid, core_str_t n);
void kwfx_put(core_buf_t *b, const char *text);
core_buf_t *kwfx_doc(void);
core_str_t kwfx_text(void);
core_str_t kwfx_example(void);

enum {
    ARENA_NEED = sizeof(keywire_store_t) + KEYWIRE_SCRATCH_BYTES,
    ARENA_ROOM = ARENA_NEED + 64,
    STARTED_UTC = 1764964800,
    LATER_UTC = 1764968400,
    FILL = 0xA5,
    BODY_ROOM = KEYWIRE_DOC_MAX + 16
};

static keywire_session_t g_session;
static keywire_session_t g_before;
static _Alignas(64) unsigned char g_arena_room[ARENA_ROOM];
static uint8_t g_done[CLUB_NET_DONE_ARG_BYTES];
static size_t g_commands;
static char g_body[BODY_ROOM];

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static bool count_command(void *ctx, const ev_t *command) {
    (void)ctx;
    (void)command;
    g_commands++;
    return true;
}

static club_net_wanted_t wanted_at(int64_t started_utc) {
    club_net_wanted_t wanted;
    keywire_fetch_arg_t arg;
    memset(&wanted, 0, sizeof wanted);
    memset(&arg, 0, sizeof arg);
    arg.started_utc = started_utc;
    wanted.call = 7;
    wanted.op = KEYWIRE_OP_FETCH;
    wanted.adapter = CLUB_ADAPTER_ACCESS;
    memcpy(wanted.arg, &arg, sizeof arg);
    return wanted;
}

static club_net_outcome_t parse_with(const club_net_wanted_t *wanted, uint16_t status, core_str_t body,
                                     size_t arena_cap) {
    core_arena_t arena;
    club_commands_t out = {NULL, count_command};
    memset(g_done, FILL, sizeof g_done);
    if (!core_arena_init(&arena, g_arena_room, arena_cap)) {
        return CLUB_NET_UNREACHABLE;
    }
    return keywire_parse(&g_session, wanted, status, body, &arena, &out, g_done);
}

static club_net_outcome_t parse_at(int64_t started_utc, uint16_t status, core_str_t body) {
    club_net_wanted_t wanted = wanted_at(started_utc);
    return parse_with(&wanted, status, body, ARENA_ROOM);
}

static keywire_done_t done_of(void) {
    keywire_done_t done;
    memcpy(&done, g_done, sizeof done);
    return done;
}

static void load_example(ctest_t *t) {
    memset(&g_session, 0, sizeof g_session);
    CHECK_EQ_I64(t, parse_at(STARTED_UTC, 200, kwfx_example()), CLUB_NET_OK);
    g_before = g_session;
}

static void expect_session_unchanged(ctest_t *t) {
    CHECK_EQ_MEM(t, &g_session, sizeof g_session, &g_before, sizeof g_before);
}

static bool done_all_zero(void) {
    for (size_t at = 0; at < sizeof g_done; at++) {
        if (g_done[at] != 0) {
            return false;
        }
    }
    return true;
}

static void t_a_good_document_replaces_the_store_and_reports_its_counts(ctest_t *t) {
    keywire_done_t done;
    memset(&g_session, FILL, sizeof g_session);
    g_commands = 0;
    CHECK_EQ_I64(t, parse_at(STARTED_UTC, 200, kwfx_example()), CLUB_NET_OK);
    done = done_of();
    CHECK_EQ_U64(t, done.n_keys, 2);
    CHECK_EQ_U64(t, done.n_skipped, 0);
    CHECK_EQ_U64(t, done.n_dropped, 0);
    CHECK_EQ_U64(t, done.doc_rc, KEYWIRE_OK);
    CHECK_EQ_U64(t, keywire_store(&g_session)->n_keys, 2);
    CHECK_EQ_I64(t, keywire_store(&g_session)->fetched_utc, STARTED_UTC);
    CHECK(t, keywire_find(keywire_store(&g_session), view("9d22a6b1")) != NULL);
    CHECK_EQ_U64(t, keywire_store(&g_session)->key[2].kid_len, 0);
    CHECK_EQ_U64(t, g_commands, 0);
}

static void t_skipped_and_dropped_keys_are_reported(ctest_t *t) {
    static const char *const kids[] = {"a", "b", "c", "d", "e", "f"};
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[{\"kty\":\"EC\"},");
    for (size_t at = 0; at < sizeof kids / sizeof kids[0]; at++) {
        kwfx_put_rsa_key(b, kids[at], kwfx_modulus_2048());
        kwfx_put(b, ",");
    }
    kwfx_put(b, "{}]}");
    CHECK_EQ_I64(t, parse_at(STARTED_UTC, 200, kwfx_text()), CLUB_NET_OK);
    CHECK_EQ_U64(t, done_of().n_keys, KEYWIRE_KEYS_CAP);
    CHECK_EQ_U64(t, done_of().n_skipped, 2);
    CHECK_EQ_U64(t, done_of().n_dropped, 2);
}

static void t_a_withdrawn_key_is_gone_after_the_next_document(ctest_t *t) {
    core_buf_t *b;
    load_example(t);
    b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_rsa_key(b, "9d22a6b1", kwfx_modulus_2048());
    kwfx_put(b, ",");
    kwfx_put_rsa_key(b, "e1f2a3b4", kwfx_modulus_4096());
    kwfx_put(b, "]}");
    CHECK_EQ_I64(t, parse_at(LATER_UTC, 200, kwfx_text()), CLUB_NET_OK);
    CHECK(t, keywire_find(keywire_store(&g_session), view("5c1f0e7a")) == NULL);
    CHECK(t, keywire_find(keywire_store(&g_session), view("e1f2a3b4")) != NULL);
    CHECK_EQ_U64(t, keywire_find(keywire_store(&g_session), view("9d22a6b1"))->n_len, kwfx_modulus_2048().len);
    CHECK_EQ_I64(t, keywire_store(&g_session)->fetched_utc, LATER_UTC);
}

static core_str_t body_copy(core_str_t body) {
    if (body.ptr == NULL || body.len > sizeof g_body) {
        return body;
    }
    memcpy(g_body, body.ptr, body.len);
    return (core_str_t){g_body, body.len};
}

static void expect_bad_document(ctest_t *t, core_str_t body, keywire_doc_rc_t rc) {
    core_str_t copy = body_copy(body);
    load_example(t);
    CHECK_EQ_I64(t, parse_at(LATER_UTC, 200, copy), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, done_of().doc_rc, rc);
    CHECK_EQ_U64(t, done_of().n_keys, 0);
    expect_session_unchanged(t);
}

static void t_a_bad_document_leaves_the_session_unchanged(ctest_t *t) {
    expect_bad_document(t, view(""), KEYWIRE_E_JSON);
    expect_bad_document(t, view("{\"keys\":["), KEYWIRE_E_JSON);
    expect_bad_document(t, view("[]"), KEYWIRE_E_SHAPE);
    expect_bad_document(t, view("{\"keys\":[]}"), KEYWIRE_E_NO_KEYS);
    expect_bad_document(t, view("{\"keys\":[{\"kty\":\"RSA\"}]}"), KEYWIRE_E_NO_KEYS);
    expect_bad_document(t, (core_str_t){NULL, 1}, KEYWIRE_E_ARG);
}

static void t_a_duplicate_kid_leaves_the_session_unchanged(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_rsa_key(b, "a", kwfx_modulus_2048());
    kwfx_put(b, ",");
    kwfx_put_rsa_key(b, "a", kwfx_modulus_4096());
    kwfx_put(b, "]}");
    expect_bad_document(t, kwfx_text(), KEYWIRE_E_DUPLICATE_KID);
}

static void t_a_body_over_the_limit_leaves_the_session_unchanged(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    for (size_t at = 0; at <= KEYWIRE_DOC_MAX; at++) {
        core_buf_put_char(b, ' ');
    }
    expect_bad_document(t, kwfx_text(), KEYWIRE_E_TOO_LARGE);
}

static void t_an_arena_without_room_for_store_and_scratch_is_a_bad_answer(ctest_t *t) {
    club_net_wanted_t wanted = wanted_at(LATER_UTC);
    load_example(t);
    CHECK_EQ_I64(t, parse_with(&wanted, 200, kwfx_example(), ARENA_NEED - 1), CLUB_NET_BAD_ANSWER);
    CHECK(t, done_all_zero());
    expect_session_unchanged(t);
    CHECK_EQ_I64(t, parse_with(&wanted, 200, kwfx_example(), sizeof(keywire_store_t)), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, parse_with(&wanted, 200, kwfx_example(), 0), CLUB_NET_BAD_ANSWER);
    expect_session_unchanged(t);
    CHECK_EQ_I64(t, parse_with(&wanted, 200, kwfx_example(), ARENA_NEED), CLUB_NET_OK);
}

static void expect_status(ctest_t *t, uint16_t status, club_net_outcome_t outcome) {
    load_example(t);
    CHECK_EQ_I64(t, parse_at(LATER_UTC, status, kwfx_example()), outcome);
    CHECK(t, done_all_zero());
    expect_session_unchanged(t);
}

static void t_statuses_other_than_200_change_nothing(ctest_t *t) {
    expect_status(t, 401, CLUB_NET_UNAUTHORIZED);
    expect_status(t, 403, CLUB_NET_UNAUTHORIZED);
    expect_status(t, 429, CLUB_NET_LIMITED);
    expect_status(t, 0, CLUB_NET_REFUSED);
    expect_status(t, 201, CLUB_NET_REFUSED);
    expect_status(t, 204, CLUB_NET_REFUSED);
    expect_status(t, 304, CLUB_NET_REFUSED);
    expect_status(t, 404, CLUB_NET_REFUSED);
    expect_status(t, 500, CLUB_NET_REFUSED);
    expect_status(t, 503, CLUB_NET_REFUSED);
}

static void t_a_wrong_operation_is_refused(ctest_t *t) {
    club_net_wanted_t wanted = wanted_at(LATER_UTC);
    load_example(t);
    wanted.op = KEYWIRE_OP_FETCH + 1;
    CHECK_EQ_I64(t, parse_with(&wanted, 200, kwfx_example(), ARENA_ROOM), CLUB_NET_REFUSED);
    wanted.op = 0;
    CHECK_EQ_I64(t, parse_with(&wanted, 200, kwfx_example(), ARENA_ROOM), CLUB_NET_REFUSED);
    CHECK(t, done_all_zero());
    expect_session_unchanged(t);
}

static void t_a_null_argument_is_refused(ctest_t *t) {
    club_net_wanted_t wanted = wanted_at(LATER_UTC);
    core_arena_t arena;
    club_commands_t out = {NULL, count_command};
    core_str_t body = kwfx_example();
    load_example(t);
    CHECK(t, core_arena_init(&arena, g_arena_room, ARENA_ROOM));
    CHECK_EQ_I64(t, keywire_parse(NULL, &wanted, 200, body, &arena, &out, g_done), CLUB_NET_REFUSED);
    CHECK_EQ_I64(t, keywire_parse(&g_session, NULL, 200, body, &arena, &out, g_done), CLUB_NET_REFUSED);
    CHECK_EQ_I64(t, keywire_parse(&g_session, &wanted, 200, body, NULL, &out, g_done), CLUB_NET_REFUSED);
    CHECK_EQ_I64(t, keywire_parse(&g_session, &wanted, 200, body, &arena, NULL, g_done), CLUB_NET_REFUSED);
    CHECK_EQ_I64(t, keywire_parse(&g_session, &wanted, 200, body, &arena, &out, NULL), CLUB_NET_REFUSED);
    expect_session_unchanged(t);
    CHECK_EQ_I64(t, keywire_parse(&g_session, &wanted, 200, body, &arena, &out, g_done), CLUB_NET_OK);
}

CTEST_SUITE("keywire_parse",
            {"a_good_document_replaces_the_store_and_reports_its_counts",
             t_a_good_document_replaces_the_store_and_reports_its_counts},
            {"skipped_and_dropped_keys_are_reported", t_skipped_and_dropped_keys_are_reported},
            {"a_withdrawn_key_is_gone_after_the_next_document", t_a_withdrawn_key_is_gone_after_the_next_document},
            {"a_bad_document_leaves_the_session_unchanged", t_a_bad_document_leaves_the_session_unchanged},
            {"a_duplicate_kid_leaves_the_session_unchanged", t_a_duplicate_kid_leaves_the_session_unchanged},
            {"a_body_over_the_limit_leaves_the_session_unchanged",
             t_a_body_over_the_limit_leaves_the_session_unchanged},
            {"an_arena_without_room_for_store_and_scratch_is_a_bad_answer",
             t_an_arena_without_room_for_store_and_scratch_is_a_bad_answer},
            {"statuses_other_than_200_change_nothing", t_statuses_other_than_200_change_nothing},
            {"a_wrong_operation_is_refused", t_a_wrong_operation_is_refused},
            {"a_null_argument_is_refused", t_a_null_argument_is_refused})
