#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

static signin_fetch_doc doc;
static const char *const two_kids[] = {"key-one", "key-two"};

static const signin_fetch_bench_ledger *book(void) {
    return signin_fetch_bench_book();
}

static void t_starts_a_fetch_after_every_start(ctest_t *test) {
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_start(1), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 1);
    CHECK_EQ_U64(test, book()->last_started.reason, SIGNIN_START);
    CHECK_EQ_U64(test, book()->last_started.call, 1);
    CHECK_EQ_U64(test, book()->wants, 1);
    signin_fetch_doc_of(&doc, two_kids, 2);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->requests, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
    CHECK_EQ_I64(test, signin_fetch_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_U64(test, book()->started, 2);
    CHECK_EQ_U64(test, book()->last_started.reason, SIGNIN_START);
    CHECK_EQ_U64(test, book()->last_started.call, 2);
}

static void t_a_good_document_fills_the_key_store(ctest_t *test) {
    signin_keys_fetched fixed;
    CHECK(test, signin_fetch_bench_begin());
    signin_fetch_doc_of(&doc, two_kids, 2);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, book()->results, 1);
    CHECK_EQ_U64(test, book()->last_result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, book()->last_result.http_status, 200);
    CHECK_EQ_U64(test, book()->fetched, 1);
    memcpy(&fixed, book()->last_fetched, sizeof fixed);
    CHECK_EQ_U64(test, fixed.issuer_bytes, strlen(signin_fetch_bench_host));
    CHECK_EQ_U64(test, fixed.keys_bytes, 2u * KEYSET_KEY_RECORD_BYTES);
    CHECK_EQ_MEM(test, book()->last_fetched + sizeof fixed, fixed.issuer_bytes, signin_fetch_bench_host,
                 strlen(signin_fetch_bench_host));
    CHECK_EQ_U64(test, book()->dones, 1);
    CHECK_EQ_U64(test, book()->ended, 1);
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, book()->last_ended.keys, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->go_seq, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->fetches, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->n_keys, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->age_known, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_calls()->count, 0);
}

static void t_the_request_is_a_get_of_the_certs_path(ctest_t *test) {
    static const char tail[] = "GETkeys.team.example\x01\x00\x15\x00/cdn-cgi/access/certs";
    const outcall_request *request = &book()->last_request;
    CHECK(test, signin_fetch_bench_begin());
    CHECK_EQ_U64(test, book()->requests, 1);
    CHECK_EQ_U64(test, request->go_seq, book()->last_go_seq);
    CHECK_EQ_U64(test, request->go_seq, signin_fetch_bench_pace()->go_seq);
    CHECK_EQ_U64(test, request->budget_ms, SIGNIN_FETCH_BUDGET_MS);
    CHECK_EQ_U64(test, request->answer_max, 65536);
    CHECK_EQ_U64(test, request->method_bytes, 3);
    CHECK_EQ_U64(test, request->host_bytes, strlen(signin_fetch_bench_host));
    CHECK_EQ_U64(test, request->path_bytes, 25);
    CHECK_EQ_U64(test, request->type_bytes + request->auth_bytes + request->capture_bytes + request->body_bytes, 0);
    CHECK_EQ_U64(test, request->to_blob, 0);
    CHECK_EQ_I64(test, request->start_by_us, signin_fetch_bench_now() + 5 * (int64_t)SIGNIN_FETCH_BENCH_SECOND);
    CHECK_EQ_I64(test, request->deadline_us, request->start_by_us + 10 * (int64_t)SIGNIN_FETCH_BENCH_SECOND);
    CHECK_EQ_MEM(test, book()->request_tail, book()->request_tail_bytes, tail, sizeof tail - 1u);
}

static core_str_t path_after_host(void) {
    uint32_t skip = 3u + (uint32_t)strlen(signin_fetch_bench_host);
    return (core_str_t){book()->request_tail + skip, book()->request_tail_bytes - skip};
}

static core_str_t no_secret(const void *context, core_str_t name, bool taken) {
    (void)context;
    (void)name;
    (void)taken;
    return (core_str_t){"", 0};
}

static void t_the_path_is_one_literal_template(ctest_t *test) {
    core_str_t path;
    cred_segment header;
    CHECK(test, signin_fetch_bench_begin());
    path = path_after_host();
    CHECK_EQ_U64(test, path.len, sizeof header + 21u);
    memcpy(&header, path.ptr, sizeof header);
    CHECK_EQ_U64(test, header.kind, CRED_LITERAL);
    CHECK_EQ_U64(test, header.operands, 0);
    CHECK_EQ_U64(test, header.bytes, 21);
    CHECK_EQ_MEM(test, path.ptr + sizeof header, 21, "/cdn-cgi/access/certs", 21);
    CHECK_EQ_I64(test, cred_check(path), CRED_OK);
}

static void t_the_filled_path_is_the_keys_path(ctest_t *test) {
    char room[64];
    core_buf_t out;
    cred_source source = {.lookup = no_secret, .context = NULL};
    cred_filled filled;
    CHECK(test, signin_fetch_bench_begin());
    CHECK(test, core_buf_init(&out, room, sizeof room));
    memset(&filled, 0, sizeof filled);
    filled.out = &out;
    filled.most = CRED_PATH_MAX;
    CHECK_EQ_I64(test, cred_fill(path_after_host(), &source, &filled), CRED_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), "/cdn-cgi/access/certs", 21);
}

static void t_the_want_names_the_key_service(ctest_t *test) {
    static const uint8_t zero[OUTCALL_ARG_BYTES] = {0};
    const outcall_want *want = &book()->last_want;
    CHECK(test, signin_fetch_bench_open());
    CHECK_EQ_I64(test, signin_fetch_bench_issuer(signin_fetch_bench_host), EVTEST_OK);
    CHECK_EQ_U64(test, want->call, 1);
    CHECK_EQ_U64(test, want->service, 1);
    CHECK_EQ_U64(test, want->operation, 1);
    CHECK_EQ_U64(test, want->budget_ms, 10000);
    CHECK_EQ_U64(test, want->attempts_max, 1);
    CHECK_EQ_MEM(test, want->arg, sizeof want->arg, zero, sizeof zero);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->last_call, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->reason, SIGNIN_START);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->go_seq, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK(test, signin_fetch_bench_in_flight());
}

static void t_no_time_in_any_payload(ctest_t *test) {
    keyset_fetch_arg_t arg;
    CHECK(test, signin_fetch_bench_begin());
    memcpy(&arg, book()->last_want.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.started_utc, 0);
    signin_fetch_doc_of(&doc, two_kids, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_answer(200, doc.text, doc.bytes), EVTEST_OK);
    CHECK_EQ_U64(test, book()->fetched_bytes, 8u + strlen(signin_fetch_bench_host) + KEYSET_KEY_RECORD_BYTES);
    CHECK_EQ_U64(test, sizeof(signin_fetch_status), 16);
    CHECK_EQ_U64(test, book()->last_ended.retry_after_s, 0);
    CHECK_EQ_I64(test, signin_fetch_bench_keys()->store.fetched_utc, signin_fetch_bench_now() / 1000000);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->mark_reserved[0], 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->mark_reserved[4], 0);
}

CTEST_SUITE("signin_fetch_flow", {"starts_a_fetch_after_every_start", t_starts_a_fetch_after_every_start},
            {"a_good_document_fills_the_key_store", t_a_good_document_fills_the_key_store},
            {"the_request_is_a_get_of_the_certs_path", t_the_request_is_a_get_of_the_certs_path},
            {"the_path_is_one_literal_template", t_the_path_is_one_literal_template},
            {"the_filled_path_is_the_keys_path", t_the_filled_path_is_the_keys_path},
            {"the_want_names_the_key_service", t_the_want_names_the_key_service},
            {"no_time_in_any_payload", t_no_time_in_any_payload})
