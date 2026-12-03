#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

static signin_fetch_doc doc;
static const char *const two_kids[] = {"key-one", "key-two"};

static const signin_fetch_bench_ledger *book(void) {
    return signin_fetch_bench_book();
}

static keyset_done_t result_arg(void) {
    keyset_done_t done;
    memcpy(&done, book()->last_result.done_arg, sizeof done);
    return done;
}

static void expect_row(ctest_t *test, uint16_t status, const char *body, uint8_t outcome) {
    uint64_t row = (uint64_t)status * 100u;
    CHECK(test, signin_fetch_bench_begin());
    CHECK_EQ_I64(test, signin_fetch_bench_answer(status, body, (uint32_t)strlen(body)), EVTEST_OK);
    CHECK_EQ_U64(test, row + book()->last_result.outcome, row + outcome);
    CHECK_EQ_U64(test, row + book()->last_ended.outcome, row + outcome);
    CHECK_EQ_U64(test, row + book()->last_ended.http_status, row + status);
    CHECK_EQ_U64(test, row + book()->ended, row + 1u);
    CHECK_EQ_U64(test, row + book()->fetched, row + (outcome == OUTCALL_OUTCOME_OK ? 1u : 0u));
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, outcome == OUTCALL_OUTCOME_OK ? 0u : 1u);
}

static void expect_bad_document(ctest_t *test, const char *body, keyset_doc_rc_t doc_rc) {
    expect_row(test, 200, body, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result_arg().doc_rc, doc_rc);
    CHECK_EQ_U64(test, result_arg().n_keys, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 0);
}

static void t_a_good_document_reports_its_counts(ctest_t *test) {
    signin_fetch_doc_of(&doc, two_kids, 2);
    doc.text[doc.bytes] = '\0';
    expect_row(test, 200, doc.text, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, result_arg().n_keys, 2);
    CHECK_EQ_U64(test, result_arg().n_skipped, 0);
    CHECK_EQ_U64(test, result_arg().n_dropped, 0);
    CHECK_EQ_U64(test, result_arg().doc_rc, KEYSET_OK);
    CHECK_EQ_U64(test, book()->last_ended.keys, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
}

static void t_skipped_and_dropped_keys_are_reported(ctest_t *test) {
    static const char *const kids[] = {"a", "b", "c", "d", "e", "f"};
    signin_fetch_doc_begin(&doc);
    signin_fetch_doc_put(&doc, "{\"keys\":[{\"kty\":\"EC\"},");
    for (uint32_t index = 0; index < 6u; index++) {
        signin_fetch_doc_key(&doc, kids[index], index + 1u);
        signin_fetch_doc_put(&doc, ",");
    }
    signin_fetch_doc_put(&doc, "{}]}");
    doc.text[doc.bytes] = '\0';
    expect_row(test, 200, doc.text, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, book()->last_ended.keys, KEYSET_KEYS_CAP);
    CHECK_EQ_U64(test, book()->last_ended.skipped, 2);
    CHECK_EQ_U64(test, book()->last_ended.dropped, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->n_skipped, 2);
    CHECK_EQ_U64(test, book()->fetched_bytes, 8u + strlen(signin_fetch_bench_host) + 4u * KEYSET_KEY_RECORD_BYTES);
}

static void t_a_bad_document_is_a_bad_answer(ctest_t *test) {
    expect_bad_document(test, "", KEYSET_E_JSON);
    expect_bad_document(test, "{\"keys\":[", KEYSET_E_JSON);
    expect_bad_document(test, "[]", KEYSET_E_SHAPE);
    expect_bad_document(test, "{\"keys\":[]}", KEYSET_E_NO_KEYS);
    expect_bad_document(test, "{\"keys\":[{\"kty\":\"RSA\"}]}", KEYSET_E_NO_KEYS);
}

static void t_a_duplicate_kid_is_a_bad_answer(ctest_t *test) {
    static const char *const kids[] = {"same", "same"};
    signin_fetch_doc_of(&doc, kids, 2);
    doc.text[doc.bytes] = '\0';
    expect_bad_document(test, doc.text, KEYSET_E_DUPLICATE_KID);
}

static void t_statuses_other_than_200_change_nothing(ctest_t *test) {
    static const uint16_t statuses[] = {401, 403, 429, 0, 201, 204, 304, 404, 500, 503};
    static const uint8_t outcomes[] = {6, 6, 7, 1, 1, 1, 1, 1, 1, 1};
    signin_fetch_doc_of(&doc, two_kids, 2);
    doc.text[doc.bytes] = '\0';
    for (uint32_t index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        expect_row(test, statuses[index], doc.text, outcomes[index]);
        CHECK(test, book()->last_result.done_arg[0] + book()->last_result.done_arg[3] == 0);
        CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 0);
    }
}

static uint8_t driver_answer(uint8_t driver_outcome, bool stored) {
    outcall_answered answered;
    evtest_event event;
    if (!signin_fetch_bench_begin()) return 99;
    answered = signin_fetch_bench_answered_of(signin_fetch_bench_book()->last_go_seq, driver_outcome, 200);
    if (!stored) return signin_fetch_bench_answered(&answered, NULL, 0) == EVTEST_OK ? book()->last_ended.outcome : 98;
    event = (evtest_event){.kind = SIGNIN_FETCH_BENCH_ANSWERED, .len = sizeof answered, .payload = &answered,
                           .time_us = signin_fetch_bench_now(), .stored = true};
    if (evtest_kit_step(signin_fetch_bench_kit(), &event) != EVTEST_OK) return 97;
    return signin_fetch_bench_pace()->last_outcome;
}

static void t_driver_outcomes_map_to_outcall_outcomes(ctest_t *test) {
    static const uint8_t expected[] = {0, 2, 2, 3, 5, 4, 8, 7, 5, 9};
    for (uint8_t driver = 1; driver < sizeof expected; driver++) {
        CHECK_EQ_U64(test, driver * 100u + driver_answer(driver, false), driver * 100u + expected[driver]);
        CHECK_EQ_U64(test, book()->fetched, 0);
    }
    CHECK_EQ_U64(test, driver_answer(10, true), OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, driver_answer(200, true), OUTCALL_OUTCOME_UNKNOWN);
}

static void t_retry_after_of_an_answer_is_capped(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, signin_fetch_bench_begin());
    answered = signin_fetch_bench_answered_of(book()->last_go_seq, 0, 429);
    answered.retry_after_s = 7200;
    CHECK_EQ_I64(test, signin_fetch_bench_answered(&answered, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->last_result.retry_after_s, 3600);
    CHECK_EQ_U64(test, book()->last_ended.retry_after_s, 3600);
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->retry_after_s, 3600);
    CHECK_EQ_U64(test, signin_fetch_bench_calls()->services[0].hold_left_s, 3600);
}

static void t_a_body_over_the_limit_is_too_large(ctest_t *test) {
    static const unsigned char hash[OUTCALL_HASH_BYTES] = {7, 1, 7};
    outcall_answered answered;
    CHECK(test, signin_fetch_bench_begin());
    signin_fetch_doc_padded(&doc, KEYSET_DOC_MAX + 1u);
    CHECK_EQ_U64(test, doc.bytes, KEYSET_DOC_MAX + 1u);
    signin_fetch_bench_blob(doc.text, doc.bytes, hash);
    answered = signin_fetch_bench_answered_of(book()->last_go_seq, 0, 200);
    answered.in_blob = 1;
    memcpy(answered.blob_hash, hash, sizeof hash);
    CHECK_EQ_I64(test, signin_fetch_bench_answered(&answered, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->last_result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result_arg().doc_rc, KEYSET_E_TOO_LARGE);
    CHECK_EQ_U64(test, book()->fetched, 0);
}

static void t_body_from_a_blob(ctest_t *test) {
    static const unsigned char hash[OUTCALL_HASH_BYTES] = {9, 9, 1};
    outcall_answered answered;
    CHECK(test, signin_fetch_bench_begin());
    signin_fetch_doc_padded(&doc, 65500);
    signin_fetch_bench_blob(doc.text, doc.bytes, hash);
    answered = signin_fetch_bench_answered_of(book()->last_go_seq, 0, 200);
    answered.in_blob = 1;
    answered.body_bytes = 0;
    memcpy(answered.blob_hash, hash, sizeof hash);
    CHECK_EQ_I64(test, signin_fetch_bench_answered(&answered, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->last_result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, result_arg().n_keys, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.key[0].kid_len, 5);
}

static void t_a_blob_not_held_is_a_bad_answer(ctest_t *test) {
    static const unsigned char held[OUTCALL_HASH_BYTES] = {1};
    static const unsigned char named[OUTCALL_HASH_BYTES] = {2};
    outcall_answered answered;
    CHECK(test, signin_fetch_bench_begin());
    signin_fetch_doc_of(&doc, two_kids, 2);
    signin_fetch_bench_blob(doc.text, doc.bytes, held);
    answered = signin_fetch_bench_answered_of(book()->last_go_seq, 0, 200);
    answered.in_blob = 1;
    memcpy(answered.blob_hash, named, sizeof named);
    CHECK_EQ_I64(test, signin_fetch_bench_answered(&answered, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, book()->last_result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result_arg().doc_rc, KEYSET_E_JSON);
}

CTEST_SUITE("signin_fetch_answer", {"a_good_document_reports_its_counts", t_a_good_document_reports_its_counts},
            {"skipped_and_dropped_keys_are_reported", t_skipped_and_dropped_keys_are_reported},
            {"a_bad_document_is_a_bad_answer", t_a_bad_document_is_a_bad_answer},
            {"a_duplicate_kid_is_a_bad_answer", t_a_duplicate_kid_is_a_bad_answer},
            {"statuses_other_than_200_change_nothing", t_statuses_other_than_200_change_nothing},
            {"driver_outcomes_map_to_outcall_outcomes", t_driver_outcomes_map_to_outcall_outcomes},
            {"retry_after_of_an_answer_is_capped", t_retry_after_of_an_answer_is_capped},
            {"a_body_over_the_limit_is_too_large", t_a_body_over_the_limit_is_too_large},
            {"body_from_a_blob", t_body_from_a_blob},
            {"a_blob_not_held_is_a_bad_answer", t_a_blob_not_held_is_a_bad_answer})
