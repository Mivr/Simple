#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_direct.h"

static bool preset_requests(uint32_t count) {
    money_bank_bank *bank = bench_world_bank();
    for (uint32_t request = 1; request <= count; request++) bench_put_request(bank, request, MONEY_BANK_CANCELLED);
    return bench_preset_bank() == EVTEST_OK;
}

static bool preset_pool_used(uint32_t used) {
    money_bank_bank *bank = bench_world_bank();
    bank->reasons_used = used;
    return bench_preset_bank() == EVTEST_OK;
}

static bool ask_valid(void) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    return payreq_bench_ask(&request, payreq_bench_reason, false) == EVTEST_OK;
}

static void t_the_last_free_slot_takes_id_2048(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_requests(BANK_REQUESTS_MAX - 1u));
    CHECK(test, ask_valid());
    CHECK(test, bench_added_as(BANK_REQUESTS_MAX));
    CHECK_EQ_U64(test, money_bank_request_count(bench_bank()), BANK_REQUESTS_MAX);
    CHECK(test, payreq_bench_is(money_bank_reason(bench_bank(), BANK_REQUESTS_MAX), payreq_bench_reason));
}

static void t_a_request_beyond_2048_is_full_and_changes_nothing(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_requests(BANK_REQUESTS_MAX));
    CHECK(test, ask_valid());
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_FULL));
    CHECK_EQ_U64(test, money_bank_request_count(bench_bank()), BANK_REQUESTS_MAX);
    CHECK_EQ_U64(test, bench_bank()->n_request_rejected, 1);
}

static void t_a_full_list_still_checks_the_fields_first(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), "BG93PRQX40017766554433");
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_requests(BANK_REQUESTS_MAX));
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_BAD_IBAN));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today() - 1, bench_iban_bg);
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_BAD_DATE));
}

static void t_a_reason_that_does_not_fit_the_pool_is_full(ctest_t *test) {
    uint32_t length = (uint32_t)strlen(payreq_bench_reason);
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_pool_used(MONEY_BANK_REASON_POOL_BYTES - length + 1u));
    CHECK(test, ask_valid());
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_FULL));
    CHECK_EQ_U64(test, money_bank_request_count(bench_bank()), 0);
}

static void t_the_last_reason_bytes_of_the_pool_still_take_a_request(ctest_t *test) {
    uint32_t length = (uint32_t)strlen(payreq_bench_reason);
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_pool_used(MONEY_BANK_REASON_POOL_BYTES - length));
    CHECK(test, ask_valid());
    CHECK(test, bench_added_as(1));
    CHECK(test, money_bank_reason_complete(bench_bank(), 1));
    CHECK_EQ_U64(test, money_bank_reason_room(bench_bank()), 0);
}

static void t_request_number_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    money_bank_bank *bank;
    CHECK(test, payreq_bench_open());
    bank = bench_world_bank();
    bank->n_requests = UINT32_MAX;
    CHECK_EQ_I64(test, bench_preset_bank(), EVTEST_OK);
    CHECK(test, ask_valid());
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_FULL));
}

static void t_reason_room_on_a_stored_pool_use_past_the_limit_is_refused(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_pool_used(UINT32_MAX));
    CHECK(test, ask_valid());
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_FULL));
    CHECK(test, preset_pool_used(MONEY_BANK_REASON_POOL_BYTES + 1u));
    CHECK(test, ask_valid());
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_FULL));
}

CTEST_SUITE("payreq_capacity",
            {"the_last_free_slot_takes_id_2048", t_the_last_free_slot_takes_id_2048},
            {"a_request_beyond_2048_is_full_and_changes_nothing", t_a_request_beyond_2048_is_full_and_changes_nothing},
            {"a_full_list_still_checks_the_fields_first", t_a_full_list_still_checks_the_fields_first},
            {"a_reason_that_does_not_fit_the_pool_is_full", t_a_reason_that_does_not_fit_the_pool_is_full},
            {"the_last_reason_bytes_of_the_pool_still_take_a_request",
             t_the_last_reason_bytes_of_the_pool_still_take_a_request},
            {"request_number_on_a_stored_count_past_the_limit_is_refused",
             t_request_number_on_a_stored_count_past_the_limit_is_refused},
            {"reason_room_on_a_stored_pool_use_past_the_limit_is_refused",
             t_reason_room_on_a_stored_pool_use_past_the_limit_is_refused})
