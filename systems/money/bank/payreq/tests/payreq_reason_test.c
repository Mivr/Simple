#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { PACKED_BYTES = 256, LETTER_BYTES = 2 };

static const char new_reason[] = "Lights and stage for July";
static payreq_reasons world_reasons;

static evtest_rc fold_reason(uint32_t request, const char *text, bool stored) {
    static _Alignas(8) unsigned char packed[PACKED_BYTES];
    bank_payreq_reason_set reason = {.request = request, .text_bytes = (uint16_t)strlen(text), .reserved = 0};
    memcpy(packed, &reason, sizeof reason);
    memcpy(packed + sizeof reason, text, reason.text_bytes);
    return payreq_bench_fold(BANK_PAYREQ_REASON_SET, packed, (uint32_t)sizeof reason + reason.text_bytes, stored);
}

static core_str_t reason_of(uint32_t request) {
    return payreq_reason_of(bench_reasons(), bench_bank(), request);
}

static const char *cyrillic(void) {
    static char text[BANK_REASON_MAX + 1];
    for (uint32_t letter = 0; letter < BANK_REASON_MAX / LETTER_BYTES; letter++) {
        text[letter * LETTER_BYTES] = (char)0xD0;
        text[letter * LETTER_BYTES + 1u] = (char)(0x90 + letter % 32u);
    }
    text[BANK_REASON_MAX] = 0;
    return text;
}

static void t_a_request_shows_the_reason_it_was_added_with(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK(test, payreq_bench_is(reason_of(1), payreq_bench_reason));
    CHECK(test, !payreq_reason_missing(bench_reasons(), bench_bank(), 1));
}

static void t_a_reason_set_replaces_the_reason_the_module_shows(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_I64(test, fold_reason(1, new_reason, false), EVTEST_OK);
    CHECK(test, payreq_bench_is(reason_of(1), new_reason));
    CHECK(test, payreq_bench_is(money_bank_reason(bench_bank(), 1), payreq_bench_reason));
    CHECK_EQ_I64(test, fold_reason(1, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, payreq_bench_is(reason_of(1), payreq_bench_reason));
    CHECK_EQ_U64(test, bench_reasons()->used, strlen(new_reason) + strlen(payreq_bench_reason));
}

static void t_the_same_reason_set_twice_takes_the_pool_once(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, fold_reason(1, new_reason, false), EVTEST_OK);
    CHECK_EQ_I64(test, fold_reason(1, new_reason, false), EVTEST_OK);
    CHECK_EQ_U64(test, bench_reasons()->used, strlen(new_reason));
    CHECK_EQ_U64(test, bench_reasons()->n_refused, 0);
}

static void t_seventy_cyrillic_letters_fill_the_reason(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, payreq_bench_ask(&request, cyrillic(), false), EVTEST_OK);
    CHECK(test, bench_added_as(1));
    CHECK(test, payreq_bench_is(reason_of(1), cyrillic()));
    CHECK_EQ_I64(test, fold_reason(2, cyrillic(), false), EVTEST_OK);
    CHECK(test, payreq_bench_is(payreq_reason_of(bench_reasons(), bench_bank(), 2), cyrillic()));
}

static void t_a_reason_set_past_the_pool_is_missing_and_counted(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    memset(&world_reasons, 0, sizeof world_reasons);
    world_reasons.used = PAYREQ_REASON_POOL_BYTES - 3u;
    CHECK_EQ_I64(test, evtest_kit_preset(payreq_bench_kit(), "bank.payreq_reasons", &world_reasons, sizeof world_reasons),
                 EVTEST_OK);
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_I64(test, fold_reason(1, new_reason, false), EVTEST_OK);
    CHECK_EQ_U64(test, reason_of(1).len, 0);
    CHECK(test, payreq_reason_missing(bench_reasons(), bench_bank(), 1));
    CHECK_EQ_U64(test, bench_reasons()->n_refused, 1);
    CHECK_EQ_I64(test, fold_reason(2, "abc", false), EVTEST_OK);
    CHECK(test, payreq_bench_is(reason_of(2), "abc"));
    CHECK_EQ_U64(test, bench_reasons()->used, PAYREQ_REASON_POOL_BYTES);
}

static void t_a_stored_reason_set_with_bad_fields_is_counted(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, fold_reason(0, new_reason, true), EVTEST_OK);
    CHECK_EQ_I64(test, fold_reason(BANK_REQUESTS_MAX + 1u, new_reason, true), EVTEST_OK);
    CHECK_EQ_I64(test, fold_reason(UINT32_MAX, new_reason, true), EVTEST_OK);
    CHECK_EQ_I64(test, fold_reason(1, "", true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_reasons()->n_refused, 4);
    CHECK_EQ_U64(test, bench_reasons()->used, 0);
}

static void t_a_request_the_bank_does_not_hold_has_no_reason(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, reason_of(1).len, 0);
    CHECK_EQ_U64(test, reason_of(0).len, 0);
    CHECK_EQ_U64(test, reason_of(UINT32_MAX).len, 0);
    CHECK(test, !payreq_reason_missing(bench_reasons(), bench_bank(), 1));
    CHECK(test, !payreq_reason_missing(NULL, NULL, 1));
}

CTEST_SUITE("payreq_reason",
            {"a_request_shows_the_reason_it_was_added_with", t_a_request_shows_the_reason_it_was_added_with},
            {"a_reason_set_replaces_the_reason_the_module_shows", t_a_reason_set_replaces_the_reason_the_module_shows},
            {"the_same_reason_set_twice_takes_the_pool_once", t_the_same_reason_set_twice_takes_the_pool_once},
            {"seventy_cyrillic_letters_fill_the_reason", t_seventy_cyrillic_letters_fill_the_reason},
            {"a_reason_set_past_the_pool_is_missing_and_counted", t_a_reason_set_past_the_pool_is_missing_and_counted},
            {"a_stored_reason_set_with_bad_fields_is_counted", t_a_stored_reason_set_with_bad_fields_is_counted},
            {"a_request_the_bank_does_not_hold_has_no_reason", t_a_request_the_bank_does_not_hold_has_no_reason})
