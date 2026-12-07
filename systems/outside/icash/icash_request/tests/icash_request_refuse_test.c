#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

enum { ITEM_KEY = 7, ITEM_POS_ID = 41 };

static bool refused_go(const outcall_go *outgoing) {
    return bench_session_open() && icash_request_bench_step_go(outgoing) == EVTEST_OK && icash_request_bench_refused();
}

static bool refused(uint16_t operation, const icash_arg *arg) {
    outcall_go outgoing = bench_go_of(operation, arg);
    return refused_go(&outgoing);
}

static void t_another_adapter_an_unknown_op_and_no_time_are_refused(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    outcall_go outgoing = bench_go_of(ICASH_OP_ITEMS, &arg);
    CHECK(test, icash_request_bench_open());
    outgoing.service = 0;
    CHECK(test, refused_go(&outgoing));
    outgoing.service = 2;
    CHECK(test, refused_go(&outgoing));
    CHECK(test, refused(11, &arg));
    CHECK(test, refused(UINT16_MAX, &arg));
    arg.now_utc = 0;
    CHECK(test, refused(ICASH_OP_ITEMS, &arg));
    arg.now_utc = -1;
    CHECK(test, refused(ICASH_OP_RECEIPT, &arg));
    CHECK(test, refused(ICASH_OP_LOGIN, &arg));
}

static bool refused_alone(uint16_t operation, const icash_arg *arg, uint16_t service) {
    outcall_go outgoing = bench_go_of(operation, arg);
    outgoing.service = service;
    return icash_request_bench_step_go(&outgoing) == EVTEST_OK && icash_request_bench_refused() && bench_session()->login_open == 0;
}

static void t_a_refused_go_without_a_session_asks_for_no_login(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    CHECK(test, icash_request_bench_open());
    CHECK(test, refused_alone(ICASH_OP_ITEMS, &arg, 2));
    arg.now_utc = 0;
    CHECK(test, refused_alone(ICASH_OP_ITEMS, &arg, ICASH_REQUEST_SERVICE));
    arg.now_utc = -1;
    CHECK(test, refused_alone(ICASH_OP_RECEIPT, &arg, ICASH_REQUEST_SERVICE));
    arg = icash_request_bench_arg();
    arg.reserved[0] = 1;
    CHECK(test, refused_alone(ICASH_OP_GROUPS, &arg, ICASH_REQUEST_SERVICE));
    CHECK(test, refused_alone(11, &arg, ICASH_REQUEST_SERVICE));
}

static void t_a_set_reserved_byte_of_the_argument_is_refused(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    CHECK(test, icash_request_bench_open());
    arg.reserved[2] = 1;
    CHECK(test, refused(ICASH_OP_ITEMS, &arg));
    arg = icash_request_bench_arg();
    arg.reserved_tail = 1;
    CHECK(test, refused(ICASH_OP_LOGIN, &arg));
    arg.reserved_tail = 0;
    CHECK(test, !refused(ICASH_OP_ITEMS, &arg));
}

static void t_a_push_without_a_catalog_or_a_waiting_change_is_refused(ctest_t *test) {
    icash_arg arg = fx_push_arg(1, 1, 0);
    CHECK(test, icash_request_bench_open());
    CHECK(test, refused(ICASH_OP_ADD, &arg));
    CHECK(test, fx_add(1, 3, "Мохито", 650) == 1);
    CHECK(test, !refused(ICASH_OP_ADD, &arg));
    CHECK(test, fx_change_failed(1, 1));
    CHECK(test, refused(ICASH_OP_ADD, &arg));
}

static void t_a_stale_rev_or_the_wrong_kind_is_refused(ctest_t *test) {
    pos_change_set base = {.mask = POS_FIELD_PRICE, .price_cents = 280};
    icash_arg arg = fx_push_arg(1, 2, 0);
    CHECK(test, icash_request_bench_open() && fx_add(1, 3, "Мохито", 650) == 1);
    CHECK(test, refused(ICASH_OP_ADD, &arg));
    arg.rev = 1;
    CHECK(test, refused(ICASH_OP_UPDATE, &arg));
    CHECK(test, fx_item(ITEM_KEY, ITEM_POS_ID) && fx_update(2, ITEM_KEY, &base, NULL) == 2);
    arg = fx_push_arg(2, 1, 0);
    CHECK(test, refused(ICASH_OP_ADD, &arg));
    CHECK(test, !refused(ICASH_OP_UPDATE, &arg));
}

static void t_a_date_outside_the_calendar_is_refused(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    CHECK(test, icash_request_bench_open());
    arg.from_utc = ICASH_REQUEST_UTC_MAX;
    CHECK(test, refused(ICASH_OP_COMPLETED, &arg));
    arg.from_utc = INT64_MAX;
    CHECK(test, refused(ICASH_OP_DELETED, &arg));
    arg.from_utc = 0;
    arg.now_utc = ICASH_REQUEST_DEFAULT_HISTORY_S;
    CHECK(test, refused(ICASH_OP_COMPLETED, &arg));
    arg.now_utc = ICASH_REQUEST_DELETED_WINDOW_S;
    CHECK(test, refused(ICASH_OP_DELETED, &arg));
    arg.now_utc = INT64_MAX;
    CHECK(test, refused(ICASH_OP_DELETED, &arg));
    arg.from_utc = ICASH_REQUEST_UTC_MAX - 1;
    CHECK(test, !refused(ICASH_OP_DELETED, &arg));
}

static void t_a_refusal_sends_nothing_and_answers_once(ctest_t *test) {
    icash_arg arg = fx_push_arg(1, 1, 0);
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, icash_request_bench_open() && bench_session_open());
    CHECK(test, icash_request_bench_go(ICASH_OP_ADD, &arg) == EVTEST_OK);
    CHECK_EQ_U64(test, icash_request_bench_outputs(), 1);
    CHECK(test, icash_request_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ICASH_OUTCALL_RESULT);
    CHECK(test, icash_request_bench_refused());
}

CTEST_SUITE("icash_request_refuse",
            {"another_adapter_an_unknown_op_and_no_time_are_refused",
             t_another_adapter_an_unknown_op_and_no_time_are_refused},
            {"a_refused_go_without_a_session_asks_for_no_login", t_a_refused_go_without_a_session_asks_for_no_login},
            {"a_set_reserved_byte_of_the_argument_is_refused", t_a_set_reserved_byte_of_the_argument_is_refused},
            {"a_push_without_a_catalog_or_a_waiting_change_is_refused",
             t_a_push_without_a_catalog_or_a_waiting_change_is_refused},
            {"a_stale_rev_or_the_wrong_kind_is_refused", t_a_stale_rev_or_the_wrong_kind_is_refused},
            {"a_date_outside_the_calendar_is_refused", t_a_date_outside_the_calendar_is_refused},
            {"a_refusal_sends_nothing_and_answers_once", t_a_refusal_sends_nothing_and_answers_once})
