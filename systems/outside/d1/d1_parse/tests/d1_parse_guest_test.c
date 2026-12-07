#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { GUEST_TEXTS = 5, STATUSES = 3, CONSTRAINTS = 3 };

static const char *const guest[GUEST_TEXTS] = {"Тодор", "Измислен", "+000 111 222 333", "todor@guest.example",
                                               "прозореца"};

static char doc_room[2048];

static bool holds_guest_text(const void *bytes, size_t count) {
    for (size_t place = 0; place < GUEST_TEXTS; place++) {
        if (d1_parse_fx_contains(bytes, count, guest[place])) return true;
    }
    return d1_parse_fx_contains(bytes, count, "no such column");
}

static const char *error_with_guest_text(const char *constraint) {
    core_buf_t out;
    (void)core_buf_init(&out, doc_room, sizeof doc_room);
    core_buf_put_str(&out, fx_text("{\"success\":false,\"errors\":[{\"code\":7500,\"message\":\""));
    core_buf_put_str(&out, fx_text(constraint));
    core_buf_put_str(&out, fx_text(": no such column Тодор Измислен, +000 111 222 333, todor@guest.example, "
                                   "прозореца\"}]}"));
    return doc_room;
}

static d1_arg_change change_arg(void) {
    d1_arg_change arg;
    memset(&arg, 0, sizeof arg);
    arg.change = 9;
    arg.kind = RESERVATIONS_KIND_UPDATE;
    arg.fields = RESERVATIONS_CHANGE_ARRIVAL;
    fx_id(fx_resv_one, arg.resv);
    return arg;
}

static bool result_holds_guest_text(void) {
    outcall_result result;
    return bench_result(&result) && holds_guest_text(&result, sizeof result);
}

static void t_no_failure_reason_or_done_byte_holds_guest_text_from_an_error(ctest_t *test) {
    const uint16_t statuses[STATUSES] = {400, 409, 500};
    const char *constraints[CONSTRAINTS] = {"CHECK constraint failed", "UNIQUE constraint failed: reservations.id",
                                            "internal"};
    d1_arg_change arg = change_arg();
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < STATUSES * CONSTRAINTS; place++) {
        const char *body = error_with_guest_text(constraints[place % CONSTRAINTS]);
        CHECK(test, d1_parse_bench_call(D1_OP_PUSH, &arg, statuses[place / CONSTRAINTS], fx_text(body)) < OUTCALL_OUTCOME_MAX);
        CHECK(test, !result_holds_guest_text());
        CHECK_EQ_U64(test, bench_total(), 1);
    }
}

static void t_no_done_byte_holds_guest_text_from_a_row(ctest_t *test) {
    d1_arg_change arg = change_arg();
    fx_row row;
    CHECK(test, d1_parse_bench_open());
    row = fx_resv_row(fx_quoted(fx_resv_one));
    CHECK_EQ_U64(test, d1_parse_bench_call(D1_OP_CHECK, &arg, BENCH_HTTP_OK, fx_answer(&row, 1)), OUTCALL_OUTCOME_OK);
    CHECK(test, !result_holds_guest_text());
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), 1);
}

static void t_no_done_byte_holds_guest_text_from_a_pull(ctest_t *test) {
    const uint16_t operations[2] = {D1_OP_RESV_ALL, D1_OP_RESV_CHANGED};
    uint8_t arg[D1_ARG_BYTES];
    static fx_row rows[2];
    CHECK(test, d1_parse_bench_open());
    memset(arg, 0, sizeof arg);
    rows[0] = fx_changed_row(fx_quoted(fx_resv_one), "\"2027-01-14T09:07:00.250\"");
    rows[1] = fx_changed_row(fx_quoted(fx_resv_two), "\"2027-01-14T09:08:00.250\"");
    for (size_t place = 0; place < 2; place++) {
        CHECK_EQ_U64(test, d1_parse_bench_call(operations[place], arg, BENCH_HTTP_OK, fx_answer(rows, 2)), OUTCALL_OUTCOME_OK);
        CHECK(test, !result_holds_guest_text());
        CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), 2);
    }
}

CTEST_SUITE("d1_parse_guest",
            {"no_failure_reason_or_done_byte_holds_guest_text_from_an_error",
             t_no_failure_reason_or_done_byte_holds_guest_text_from_an_error},
            {"no_done_byte_holds_guest_text_from_a_row", t_no_done_byte_holds_guest_text_from_a_row},
            {"no_done_byte_holds_guest_text_from_a_pull", t_no_done_byte_holds_guest_text_from_a_pull})
