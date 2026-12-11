#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { ROOM = 1024, BUDGET_MS = 10000 };

static unsigned char room[ROOM];
static const char HOST[] = "api.example.net";
static const char OTHER[] = "other.example.net";
static const char PATH[] = "/v1/items";
static const char BODY[] = "{\"items\":[]}";

static https_outcome call(const char *host, const char *path, https_reply *reply) {
    https_wire wire = {.method = core_str_from_cstr("GET"), .host = core_str_from_cstr(host),
                       .path = core_str_from_cstr(path)};
    https_exchange exchange = {.wire = &wire, .deadline_ms = hostsim_now(&fix_sim) + BUDGET_MS, .answer = room,
                               .capacity = sizeof room};
    root_asked asked = {.exchange = &exchange, .reply = reply};
    return fix_sim.world.transport.exchange(fix_sim.world.transport.context, &asked);
}

static hostsim_answer plain(void) {
    return (hostsim_answer){.host = core_str_from_cstr(HOST), .path = core_str_from_cstr(PATH),
                            .body = core_str_from_cstr(BODY), .status = 200, .outcome = HTTPS_ANSWERED, .exchanged = 1};
}

static void t_a_rule_answers_its_host_and_path(ctest_t *test) {
    hostsim_answer answer = plain();
    https_reply reply;
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 1);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, reply.status, 200);
    CHECK_EQ_U64(test, reply.exchanged, 1);
    CHECK_EQ_MEM(test, room, reply.body_len, BODY, sizeof BODY - 1u);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 1);
    CHECK_EQ_U64(test, hostsim_exchange_at(&fix_sim, 0)->rule, 1);
    CHECK_EQ_U64(test, hostsim_exchange_at(&fix_sim, 0)->at_ms, hostsim_now(&fix_sim));
}

static void t_an_unmatched_request_is_unreachable_and_not_exchanged(ctest_t *test) {
    hostsim_answer answer = plain();
    https_reply reply;
    CHECK(test, fix_init());
    CHECK(test, hostsim_rule_add(&fix_sim, &answer) == 1);
    CHECK_EQ_I64(test, call(OTHER, PATH, &reply), HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, reply.exchanged, 0);
    CHECK_EQ_I64(test, call(HOST, "/v1/other", &reply), HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, hostsim_unmatched(&fix_sim), 2);
    CHECK_EQ_U64(test, hostsim_exchanges(&fix_sim), 2);
    CHECK_EQ_U64(test, hostsim_exchange_at(&fix_sim, 1)->rule, 0);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 0);
}

static void t_a_rule_of_one_time_gives_way_to_the_next(ctest_t *test) {
    hostsim_answer failing = plain();
    hostsim_answer healthy = plain();
    https_reply reply;
    CHECK(test, fix_init());
    failing.outcome = HTTPS_ANSWERED;
    failing.status = 429;
    failing.retry_after_s = 600;
    failing.body = (core_str_t){NULL, 0};
    failing.times = 1;
    CHECK(test, hostsim_rule_add(&fix_sim, &failing) == 1);
    CHECK(test, hostsim_rule_add(&fix_sim, &healthy) == 2);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, reply.status, 429);
    CHECK_EQ_U64(test, reply.retry_after_s, 600);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, reply.status, 200);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 1);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 2);
}

static void t_a_failure_keeps_its_scripted_exchanged(ctest_t *test) {
    hostsim_answer refused = plain();
    https_reply reply;
    CHECK(test, fix_init());
    refused.outcome = HTTPS_TLS;
    refused.exchanged = 0;
    CHECK(test, hostsim_rule_add(&fix_sim, &refused) == 1);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_TLS);
    CHECK_EQ_U64(test, reply.exchanged, 0);
    CHECK_EQ_U64(test, reply.body_len, 0);
}

static void t_a_delay_past_the_deadline_times_out(ctest_t *test) {
    hostsim_answer slow = plain();
    https_reply reply;
    uint64_t began;
    CHECK(test, fix_init());
    slow.delay_ms = BUDGET_MS + 1u;
    CHECK(test, hostsim_rule_add(&fix_sim, &slow) == 1);
    began = hostsim_now(&fix_sim);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_TIMEOUT);
    CHECK_EQ_U64(test, reply.exchanged, 1);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim) - began, BUDGET_MS);
    slow.delay_ms = 250;
    CHECK(test, fix_init());
    CHECK(test, hostsim_rule_add(&fix_sim, &slow) == 1);
    began = hostsim_now(&fix_sim);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim) - began, 250);
}

static void t_a_body_over_the_room_is_too_large(ctest_t *test) {
    static char big[ROOM + 1];
    hostsim_answer answer = plain();
    https_reply reply;
    CHECK(test, fix_init());
    memset(big, 'a', sizeof big);
    answer.body = (core_str_t){big, sizeof big};
    CHECK(test, hostsim_rule_add(&fix_sim, &answer) == 1);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_TOO_LARGE);
    CHECK_EQ_U64(test, reply.exchanged, 1);
    CHECK_EQ_U64(test, reply.body_len, 0);
}

static void t_a_rule_needs_a_host_and_a_known_outcome(ctest_t *test) {
    hostsim_answer answer = plain();
    CHECK(test, fix_init());
    answer.outcome = HTTPS_NO_SECRET;
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 0);
    answer = plain();
    answer.host = (core_str_t){NULL, 0};
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 0);
    answer = plain();
    for (uint32_t index = 0; index < HOSTSIM_RULES; index++) CHECK(test, hostsim_rule_add(&fix_sim, &answer) != 0);
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 0);
}

static void t_the_keys_rule_serves_the_fixture_jwks(ctest_t *test) {
    https_reply reply;
    core_str_t jwks = hostsim_jwks();
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 1);
    CHECK_EQ_I64(test, call("sign-in.example.com", "/cdn-cgi/access/certs", &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, reply.status, 200);
    CHECK_EQ_MEM(test, room, reply.body_len, jwks.ptr, jwks.len);
}

static uint32_t served;

static https_outcome serve_plain(void *context, const https_exchange *exchange, https_reply *reply) {
    const char *answer = context;
    size_t length = strlen(answer);
    served++;
    if (length > exchange->capacity) return HTTPS_TOO_LARGE;
    memcpy(exchange->answer, answer, length);
    reply->status = 201;
    reply->exchanged = 1;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

static void t_a_request_no_rule_takes_goes_to_the_server(ctest_t *test) {
    static char answer_text[] = "{\"served\":1}";
    hostsim_config config = {.serve = serve_plain, .serve_context = answer_text};
    hostsim_answer answer = plain();
    https_reply reply;
    served = 0;
    CHECK(test, fix_init_with(&config));
    CHECK(test, hostsim_rule_add(&fix_sim, &answer) == 1);
    CHECK_EQ_I64(test, call(HOST, PATH, &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, reply.status, 200);
    CHECK_EQ_U64(test, served, 0);
    CHECK_EQ_I64(test, call(OTHER, PATH, &reply), HTTPS_ANSWERED);
    CHECK_EQ_U64(test, reply.status, 201);
    CHECK_EQ_MEM(test, room, reply.body_len, answer_text, sizeof answer_text - 1u);
    CHECK_EQ_U64(test, served, 1);
    CHECK_EQ_U64(test, hostsim_unmatched(&fix_sim), 0);
}

static uint64_t blob_free(void) {
    ports_kfs_t blobs = hostsim_files(&fix_sim, HOSTSIM_PLACE_BLOBS);
    uint64_t free_bytes = 0;
    return blobs.ops->free_bytes(blobs.ctx, &free_bytes) == PORTS_KFS_OK ? free_bytes : 0;
}

enum { BIG_BLOBS = 16777216, BIG_STORAGE = BIG_BLOBS + 65536 };

static _Alignas(16) unsigned char big_storage[BIG_STORAGE];

static void t_a_blob_place_of_the_callers_size(ctest_t *test) {
    hostsim_config config = {.blobs = {big_storage, sizeof big_storage, BIG_BLOBS}};
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, blob_free(), HOSTSIM_BLOB_BYTES);
    CHECK(test, fix_init_with(&config));
    CHECK_EQ_U64(test, blob_free(), BIG_BLOBS);
    config.blobs.storage_bytes = BIG_BLOBS / 2u;
    CHECK(test, fix_init_with(&config));
    CHECK_EQ_U64(test, blob_free(), HOSTSIM_BLOB_BYTES);
}

CTEST_SUITE("hostsim_https", {"a_rule_answers_its_host_and_path", t_a_rule_answers_its_host_and_path},
            {"an_unmatched_request_is_unreachable_and_not_exchanged",
             t_an_unmatched_request_is_unreachable_and_not_exchanged},
            {"a_rule_of_one_time_gives_way_to_the_next", t_a_rule_of_one_time_gives_way_to_the_next},
            {"a_failure_keeps_its_scripted_exchanged", t_a_failure_keeps_its_scripted_exchanged},
            {"a_delay_past_the_deadline_times_out", t_a_delay_past_the_deadline_times_out},
            {"a_body_over_the_room_is_too_large", t_a_body_over_the_room_is_too_large},
            {"a_rule_needs_a_host_and_a_known_outcome", t_a_rule_needs_a_host_and_a_known_outcome},
            {"the_keys_rule_serves_the_fixture_jwks", t_the_keys_rule_serves_the_fixture_jwks},
            {"a_request_no_rule_takes_goes_to_the_server", t_a_request_no_rule_takes_goes_to_the_server},
            {"a_blob_place_of_the_callers_size", t_a_blob_place_of_the_callers_size})
