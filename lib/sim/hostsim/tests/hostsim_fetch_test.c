#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { BLOB_BODY_BYTES = 65450, LISTED_MOST = 8, MINUTE_MS = 61000, UNAVAILABLE = 503 };

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";
static char blob_body[BLOB_BODY_BYTES];

static uint32_t failing_rule(uint32_t times) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = core_str_from_cstr(KEYS_PATH),
                             .status = UNAVAILABLE, .outcome = HTTPS_ANSWERED, .exchanged = 1, .times = times};
    return hostsim_rule_add(&fix_sim, &answer);
}

static uint32_t keys_held(void) {
    const signin_store *keys = fix_keys();
    return keys == NULL ? UINT32_MAX : keys->store.n_keys;
}

static bool serving(void) {
    return fix_start() == HOSTSIM_RUNNING && hostsim_quiesce(&fix_sim) == HOSTSIM_RUNNING;
}

static uint32_t call_now(const char *token_name) {
    uint32_t client = fix_call(hostsim_now(&fix_sim), token_name);
    if (client == 0 || hostsim_quiesce(&fix_sim) != HOSTSIM_RUNNING) return 0;
    return client;
}

static uint32_t blob_files(void) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_BLOBS);
    static ports_kfs_dirent_t listed[LISTED_MOST];
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){"", 0}, listed, LISTED_MOST, &count, &more) != PORTS_KFS_OK) return 0;
    return more ? UINT32_MAX : count;
}

static void t_a_fetch_follows_every_start(ctest_t *test) {
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 1);
    CHECK(test, serving());
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 1);
    CHECK_EQ_U64(test, keys_held(), 1);
    CHECK_EQ_U64(test, fix_pace()->fetches, 1);
    CHECK_EQ_U64(test, fix_pace()->reason, SIGNIN_START);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, serving());
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 2);
    CHECK_EQ_U64(test, keys_held(), 1);
    CHECK_EQ_U64(test, fix_pace()->fetches, 2);
    CHECK_EQ_U64(test, fix_pace()->reason, SIGNIN_START);
    hostsim_crash(&fix_sim);
    CHECK(test, serving());
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 3);
    CHECK_EQ_U64(test, keys_held(), 1);
    CHECK_EQ_U64(test, fix_pace()->failures, 0);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, hostsim_unmatched(&fix_sim), 0);
    CHECK(test, fix_replays_same());
}

static void t_the_keys_are_empty_after_a_start_until_its_fetch(ctest_t *test) {
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 1);
    CHECK(test, serving());
    CHECK_EQ_U64(test, keys_held(), 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, failing_rule(1), 2);
    fix_sim.rules[0].answer.times = 1;
    CHECK(test, serving());
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 1);
    CHECK_EQ_U64(test, keys_held(), 0);
    CHECK_EQ_U64(test, fix_pace()->failures, 1);
}

static void t_tokens_are_no_keys_until_a_fetch_succeeds(ctest_t *test) {
    uint32_t refused;
    uint32_t admitted;
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, failing_rule(1), 1);
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 2);
    CHECK(test, serving());
    CHECK_EQ_U64(test, fix_pace()->failures, 1);
    refused = call_now("caller01");
    CHECK(test, fix_answer_has(refused, "present 1 verdict 05 email "));
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 0);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, MINUTE_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 1);
    CHECK_EQ_U64(test, keys_held(), 1);
    admitted = call_now("caller01");
    CHECK(test, fix_answer_has(admitted, "present 1 verdict 00 email caller01@example.org"));
    CHECK_EQ_U64(test, fix_book_of()->signed_in, 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

static void t_a_fixture_token_signs_a_caller_in(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    uint32_t expired;
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 1);
    CHECK(test, serving());
    first = call_now("caller01");
    second = call_now("caller02");
    expired = call_now("expired");
    CHECK(test, fix_answer_has(first, "HTTP/1.1 200 X\r\n"));
    CHECK(test, fix_answer_has(first, "present 1 verdict 00 email caller01@example.org"));
    CHECK(test, fix_answer_has(second, "present 1 verdict 00 email caller02@example.org"));
    CHECK(test, fix_answer_has(expired, "present 1 verdict 14 email "));
    CHECK_EQ_U64(test, fix_book_of()->signed_in, 2);
    CHECK_EQ_U64(test, fix_book_of()->received, 3);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

static uint32_t serve_keys_padded(void) {
    core_str_t jwks = hostsim_jwks();
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = core_str_from_cstr(KEYS_PATH),
                             .body = {blob_body, sizeof blob_body}, .status = 200, .outcome = HTTPS_ANSWERED,
                             .exchanged = 1};
    memset(blob_body, ' ', sizeof blob_body);
    memcpy(blob_body, jwks.ptr, jwks.len);
    return hostsim_rule_add(&fix_sim, &answer);
}

static void t_a_fetch_answered_from_a_blob_fills_the_keys(ctest_t *test) {
    uint32_t client;
    CHECK(test, sizeof blob_body > HTTPS_INLINE_MAX && sizeof blob_body <= KEYSET_DOC_MAX);
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, serve_keys_padded(), 1);
    CHECK(test, serving());
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 1);
    CHECK_EQ_U64(test, fix_book_of()->stored, 1);
    CHECK_EQ_U64(test, blob_files(), 1);
    CHECK_EQ_U64(test, keys_held(), 1);
    CHECK_EQ_U64(test, fix_pace()->failures, 0);
    client = call_now("caller03");
    CHECK(test, fix_answer_has(client, "present 1 verdict 00 email caller03@example.org"));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

static void t_a_keys_answer_stored_as_a_blob_reaches_the_demo_front(ctest_t *test) {
    const outcall_blobs *blobs;
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, serve_keys_padded(), 1);
    CHECK(test, serving());
    blobs = fix_blobs();
    CHECK(test, blobs != NULL);
    if (blobs == NULL) return;
    CHECK_EQ_U64(test, blobs->system, FIX_FRONT + 1u);
    CHECK_EQ_U64(test, blobs->by_outcome[0], 1);
    for (uint32_t outcome = 1; outcome < OUTCALL_BLOB_OUTCOMES; outcome++) CHECK_EQ_U64(test, blobs->by_outcome[outcome], 0);
    CHECK_EQ_U64(test, fix_book_of()->stored, 1);
    CHECK_EQ_U64(test, fix_kinds_in_file(FIX_STORED), 1);
    CHECK_EQ_U64(test, keys_held(), 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

CTEST_SUITE("hostsim_fetch", {"a_fetch_follows_every_start", t_a_fetch_follows_every_start},
            {"the_keys_are_empty_after_a_start_until_its_fetch", t_the_keys_are_empty_after_a_start_until_its_fetch},
            {"tokens_are_no_keys_until_a_fetch_succeeds", t_tokens_are_no_keys_until_a_fetch_succeeds},
            {"a_fixture_token_signs_a_caller_in", t_a_fixture_token_signs_a_caller_in},
            {"a_fetch_answered_from_a_blob_fills_the_keys", t_a_fetch_answered_from_a_blob_fills_the_keys},
            {"a_keys_answer_stored_as_a_blob_reaches_the_demo_front",
             t_a_keys_answer_stored_as_a_blob_reaches_the_demo_front})
