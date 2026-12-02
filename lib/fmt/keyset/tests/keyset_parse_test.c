#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"

enum {
    ARENA_NEED = sizeof(keyset_store_t) + KEYSET_SCRATCH_BYTES,
    ARENA_ROOM = ARENA_NEED + 64,
    STARTED_UTC = 1764964800,
    LATER_UTC = 1764968400,
    FILL = 0xA5,
    BODY_ROOM = KEYSET_DOC_MAX + 16
};

static keyset_session_t g_session;
static keyset_session_t g_before;
static _Alignas(64) unsigned char g_arena_room[ARENA_ROOM];
static uint8_t g_done[KEYSET_DONE_ARG_BYTES];
static char g_body[BODY_ROOM];

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static keyset_wanted_t wanted_at(int64_t started_utc) {
    keyset_wanted_t wanted;
    keyset_fetch_arg_t arg;
    memset(&wanted, 0, sizeof wanted);
    memset(&arg, 0, sizeof arg);
    arg.started_utc = started_utc;
    wanted.operation = KEYSET_OP_FETCH;
    memcpy(wanted.arg, &arg, sizeof arg);
    return wanted;
}

static keyset_outcome_t parse_with(const keyset_wanted_t *wanted, uint16_t status, core_str_t body,
                                     size_t arena_cap) {
    core_arena_t arena;
    keyset_answer_t answer = {wanted, body, status};
    memset(g_done, FILL, sizeof g_done);
    if (!core_arena_init(&arena, g_arena_room, arena_cap)) {
        return KEYSET_NET_UNREACHABLE;
    }
    return keyset_parse(&g_session, &answer, &arena, g_done);
}

static keyset_outcome_t parse_at(int64_t started_utc, uint16_t status, core_str_t body) {
    keyset_wanted_t wanted = wanted_at(started_utc);
    return parse_with(&wanted, status, body, ARENA_ROOM);
}

static keyset_done_t done_of(void) {
    keyset_done_t done;
    memcpy(&done, g_done, sizeof done);
    return done;
}

static void load_example(ctest_t *test) {
    memset(&g_session, 0, sizeof g_session);
    CHECK_EQ_I64(test, parse_at(STARTED_UTC, 200, ksfx_example()), KEYSET_NET_OK);
    g_before = g_session;
}

static void expect_session_unchanged(ctest_t *test) {
    CHECK_EQ_MEM(test, &g_session, sizeof g_session, &g_before, sizeof g_before);
}

static bool done_all_zero(void) {
    for (size_t index = 0; index < sizeof g_done; index++) {
        if (g_done[index] != 0) {
            return false;
        }
    }
    return true;
}

static void t_a_good_document_replaces_the_store_and_reports_its_counts(ctest_t *test) {
    keyset_done_t done;
    memset(&g_session, FILL, sizeof g_session);
    CHECK_EQ_I64(test, parse_at(STARTED_UTC, 200, ksfx_example()), KEYSET_NET_OK);
    done = done_of();
    CHECK_EQ_U64(test, done.n_keys, 2);
    CHECK_EQ_U64(test, done.n_skipped, 0);
    CHECK_EQ_U64(test, done.n_dropped, 0);
    CHECK_EQ_U64(test, done.doc_rc, KEYSET_OK);
    CHECK_EQ_U64(test, keyset_store(&g_session)->n_keys, 2);
    CHECK_EQ_I64(test, keyset_store(&g_session)->fetched_utc, STARTED_UTC);
    CHECK(test, keyset_find(keyset_store(&g_session), view("9d22a6b1")) != NULL);
    CHECK_EQ_U64(test, keyset_store(&g_session)->key[2].kid_len, 0);
}

static void t_skipped_and_dropped_keys_are_reported(ctest_t *test) {
    static const char *const kids[] = {"a", "b", "c", "d", "e", "f"};
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[{\"kty\":\"EC\"},");
    for (size_t index = 0; index < sizeof kids / sizeof kids[0]; index++) {
        ksfx_put_rsa_key(doc, kids[index], ksfx_modulus_2048());
        ksfx_put(doc, ",");
    }
    ksfx_put(doc, "{}]}");
    CHECK_EQ_I64(test, parse_at(STARTED_UTC, 200, ksfx_text()), KEYSET_NET_OK);
    CHECK_EQ_U64(test, done_of().n_keys, KEYSET_KEYS_CAP);
    CHECK_EQ_U64(test, done_of().n_skipped, 2);
    CHECK_EQ_U64(test, done_of().n_dropped, 2);
}

static void t_a_withdrawn_key_is_gone_after_the_next_document(ctest_t *test) {
    core_buf_t *doc;
    load_example(test);
    doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "9d22a6b1", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "e1f2a3b4", ksfx_modulus_4096());
    ksfx_put(doc, "]}");
    CHECK_EQ_I64(test, parse_at(LATER_UTC, 200, ksfx_text()), KEYSET_NET_OK);
    CHECK(test, keyset_find(keyset_store(&g_session), view("5c1f0e7a")) == NULL);
    CHECK(test, keyset_find(keyset_store(&g_session), view("e1f2a3b4")) != NULL);
    CHECK_EQ_U64(test, keyset_find(keyset_store(&g_session), view("9d22a6b1"))->n_len, ksfx_modulus_2048().len);
    CHECK_EQ_I64(test, keyset_store(&g_session)->fetched_utc, LATER_UTC);
}

static core_str_t body_copy(core_str_t body) {
    if (body.ptr == NULL || body.len > sizeof g_body) {
        return body;
    }
    memcpy(g_body, body.ptr, body.len);
    return (core_str_t){g_body, body.len};
}

static void expect_bad_document(ctest_t *test, core_str_t body, keyset_doc_rc_t result) {
    core_str_t copy = body_copy(body);
    load_example(test);
    CHECK_EQ_I64(test, parse_at(LATER_UTC, 200, copy), KEYSET_NET_BAD_ANSWER);
    CHECK_EQ_U64(test, done_of().doc_rc, result);
    CHECK_EQ_U64(test, done_of().n_keys, 0);
    expect_session_unchanged(test);
}

static void t_a_bad_document_leaves_the_session_unchanged(ctest_t *test) {
    expect_bad_document(test, view(""), KEYSET_E_JSON);
    expect_bad_document(test, view("{\"keys\":["), KEYSET_E_JSON);
    expect_bad_document(test, view("[]"), KEYSET_E_SHAPE);
    expect_bad_document(test, view("{\"keys\":[]}"), KEYSET_E_NO_KEYS);
    expect_bad_document(test, view("{\"keys\":[{\"kty\":\"RSA\"}]}"), KEYSET_E_NO_KEYS);
    expect_bad_document(test, (core_str_t){NULL, 1}, KEYSET_E_ARG);
}

static void t_a_duplicate_kid_leaves_the_session_unchanged(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "a", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "a", ksfx_modulus_4096());
    ksfx_put(doc, "]}");
    expect_bad_document(test, ksfx_text(), KEYSET_E_DUPLICATE_KID);
}

static void t_a_body_over_the_limit_leaves_the_session_unchanged(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    for (size_t index = 0; index <= KEYSET_DOC_MAX; index++) {
        core_buf_put_char(doc, ' ');
    }
    expect_bad_document(test, ksfx_text(), KEYSET_E_TOO_LARGE);
}

static void t_an_arena_without_room_for_store_and_scratch_is_a_bad_answer(ctest_t *test) {
    keyset_wanted_t wanted = wanted_at(LATER_UTC);
    load_example(test);
    CHECK_EQ_I64(test, parse_with(&wanted, 200, ksfx_example(), ARENA_NEED - 1), KEYSET_NET_BAD_ANSWER);
    CHECK(test, done_all_zero());
    expect_session_unchanged(test);
    CHECK_EQ_I64(test, parse_with(&wanted, 200, ksfx_example(), sizeof(keyset_store_t)), KEYSET_NET_BAD_ANSWER);
    CHECK_EQ_I64(test, parse_with(&wanted, 200, ksfx_example(), 0), KEYSET_NET_BAD_ANSWER);
    expect_session_unchanged(test);
    CHECK_EQ_I64(test, parse_with(&wanted, 200, ksfx_example(), ARENA_NEED), KEYSET_NET_OK);
}

static void expect_status(ctest_t *test, uint16_t status, keyset_outcome_t outcome) {
    load_example(test);
    CHECK_EQ_I64(test, parse_at(LATER_UTC, status, ksfx_example()), outcome);
    CHECK(test, done_all_zero());
    expect_session_unchanged(test);
}

static void t_statuses_other_than_200_change_nothing(ctest_t *test) {
    expect_status(test, 401, KEYSET_NET_UNAUTHORIZED);
    expect_status(test, 403, KEYSET_NET_UNAUTHORIZED);
    expect_status(test, 429, KEYSET_NET_LIMITED);
    expect_status(test, 0, KEYSET_NET_REFUSED);
    expect_status(test, 201, KEYSET_NET_REFUSED);
    expect_status(test, 204, KEYSET_NET_REFUSED);
    expect_status(test, 304, KEYSET_NET_REFUSED);
    expect_status(test, 404, KEYSET_NET_REFUSED);
    expect_status(test, 500, KEYSET_NET_REFUSED);
    expect_status(test, 503, KEYSET_NET_REFUSED);
}

static void t_a_wrong_operation_is_refused(ctest_t *test) {
    keyset_wanted_t wanted = wanted_at(LATER_UTC);
    load_example(test);
    wanted.operation = KEYSET_OP_FETCH + 1;
    CHECK_EQ_I64(test, parse_with(&wanted, 200, ksfx_example(), ARENA_ROOM), KEYSET_NET_REFUSED);
    wanted.operation = 0;
    CHECK_EQ_I64(test, parse_with(&wanted, 200, ksfx_example(), ARENA_ROOM), KEYSET_NET_REFUSED);
    CHECK(test, done_all_zero());
    expect_session_unchanged(test);
}

static void t_a_null_argument_is_refused(ctest_t *test) {
    keyset_wanted_t wanted = wanted_at(LATER_UTC);
    keyset_answer_t answer = {&wanted, ksfx_example(), 200};
    keyset_answer_t no_wanted = {NULL, ksfx_example(), 200};
    core_arena_t arena;
    load_example(test);
    CHECK(test, core_arena_init(&arena, g_arena_room, ARENA_ROOM));
    CHECK_EQ_I64(test, keyset_parse(NULL, &answer, &arena, g_done), KEYSET_NET_REFUSED);
    CHECK_EQ_I64(test, keyset_parse(&g_session, NULL, &arena, g_done), KEYSET_NET_REFUSED);
    CHECK_EQ_I64(test, keyset_parse(&g_session, &no_wanted, &arena, g_done), KEYSET_NET_REFUSED);
    CHECK_EQ_I64(test, keyset_parse(&g_session, &answer, NULL, g_done), KEYSET_NET_REFUSED);
    CHECK_EQ_I64(test, keyset_parse(&g_session, &answer, &arena, NULL), KEYSET_NET_REFUSED);
    expect_session_unchanged(test);
    CHECK_EQ_I64(test, keyset_parse(&g_session, &answer, &arena, g_done), KEYSET_NET_OK);
}

CTEST_SUITE("keyset_parse",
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
