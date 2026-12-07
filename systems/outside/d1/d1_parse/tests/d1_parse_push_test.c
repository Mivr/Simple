#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { HTTP_BAD = 400, HTTP_SERVER = 500, CONSTRAINTS = 6, CHANGE = 777, ARRIVAL_LATE = 1335 };

static const char *const messages[CONSTRAINTS] = {
    "UNIQUE constraint failed: reservations.event_id, reservations.table_id: SQLITE_CONSTRAINT",
    "UNIQUE constraint failed: reservations.event_id, reservations.normalized_email",
    "UNIQUE constraint failed: reservations.manage_token", "FOREIGN KEY constraint failed",
    "CHECK constraint failed: party_size BETWEEN 1 AND 20", "NOT NULL constraint failed: reservations.name"};
static const char *const reasons[CONSTRAINTS] = {"website: table taken",        "website: guest already booked",
                                                 "website: manage token clash", "website: no such event",
                                                 "website: value refused",      "website: value missing"};

static char doc_room[1024];

static d1_arg_change arg_of(uint8_t kind) {
    d1_arg_change arg;
    memset(&arg, 0, sizeof arg);
    arg.change = CHANGE;
    arg.kind = kind;
    arg.fields = kind == RESERVATIONS_KIND_BOOK ? RESERVATIONS_CHANGE_FIELDS_ALL : RESERVATIONS_CHANGE_ARRIVAL;
    arg.arrival_min = ARRIVAL_LATE;
    fx_id(fx_resv_one, arg.resv);
    return arg;
}

static uint8_t push_kind(uint8_t kind, uint16_t status, const char *body, d1_done_change *done) {
    d1_arg_change arg = arg_of(kind);
    outcall_result result;
    uint8_t outcome = d1_parse_bench_call(D1_OP_PUSH, &arg, status, fx_text(body));
    memset(done, 0xAA, sizeof *done);
    if (bench_result(&result)) memcpy(done, result.done_arg, sizeof *done);
    return outcome;
}

static uint8_t push(uint16_t status, const char *body, d1_done_change *done) {
    return push_kind(RESERVATIONS_KIND_UPDATE, status, body, done);
}

static const char *error_body(const char *message, const char *code) {
    core_buf_t out;
    (void)core_buf_init(&out, doc_room, sizeof doc_room);
    core_buf_put_str(&out, fx_text("{\"result\":null,\"success\":false,\"errors\":[{\"code\":"));
    core_buf_put_str(&out, fx_text(code));
    core_buf_put_str(&out, fx_text(",\"message\":\""));
    core_buf_put_str(&out, fx_text(message));
    core_buf_put_str(&out, fx_text("\"},{\"code\":1,\"message\":\"CHECK constraint failed\"}],\"messages\":[]}"));
    return doc_room;
}

static bool failed_with(const d1_done_change *done, const char *reason) {
    char want[D1_DONE_CHANGE_TAIL_BYTES];
    memset(want, 0, sizeof want);
    memcpy(want, reason, strlen(reason));
    return done->verdict == D1_DONE_FAILED && done->change == CHANGE &&
           memcmp(done->reserved_tail, want, sizeof want) == 0 && bench_total() == 1;
}

static void t_a_write_that_changed_a_row_is_applied(ctest_t *test) {
    d1_done_change done;
    const char *body = "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"served_by\":\"x\",\"changes\":1,"
                       "\"last_row_id\":9}}],\"errors\":[],\"messages\":[],\"success\":true}";
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, push(BENCH_HTTP_OK, body, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_APPLIED);
    CHECK_EQ_U64(test, done.change, CHANGE);
    CHECK_EQ_U64(test, bench_total(), 1);
}

static void t_a_write_that_changed_nothing_is_unsure(ctest_t *test) {
    d1_done_change done;
    const char *zero = "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],\"success\":true}";
    const char *none = "{\"result\":[{\"results\":[],\"success\":true}],\"success\":true}";
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, push(BENCH_HTTP_OK, zero, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_U64(test, push(BENCH_HTTP_OK, none, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_U64(test, push(BENCH_HTTP_OK, "{\"result\":[{\"success\":true}],\"success\":false}", &done),
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_NONE);
}

static void t_each_constraint_fails_the_change_at_400_and_at_500(ctest_t *test) {
    const uint16_t statuses[2] = {HTTP_BAD, HTTP_SERVER};
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < CONSTRAINTS * 2; place++) {
        d1_done_change done;
        CHECK_EQ_U64(test, push(statuses[place % 2], error_body(messages[place / 2], "7500"), &done),
                     OUTCALL_OUTCOME_OK);
        CHECK(test, failed_with(&done, reasons[place / 2]));
    }
}

static void t_a_primary_key_clash_of_a_booking_is_unsure_at_400_and_at_500(ctest_t *test) {
    d1_done_change done;
    const char *body;
    CHECK(test, d1_parse_bench_open());
    body = error_body("UNIQUE constraint failed: reservations.id", "7500");
    CHECK_EQ_U64(test, push_kind(RESERVATIONS_KIND_BOOK, HTTP_BAD, body, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_U64(test, push_kind(RESERVATIONS_KIND_BOOK, HTTP_SERVER, body, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_U64(test, bench_total(), 1);
}

static void t_another_client_error_fails_with_its_code_only(ctest_t *test) {
    d1_done_change done;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, push(409, error_body("no such table: Тодор Измислен", "7500"), &done), OUTCALL_OUTCOME_OK);
    CHECK(test, failed_with(&done, "website: refused (code 7500)"));
    CHECK(test, !d1_parse_fx_contains(&done, sizeof done, "Тодор"));
}

static void t_another_server_error_is_unreachable_and_judges_nothing(ctest_t *test) {
    d1_done_change done;
    uint8_t zero[sizeof done];
    CHECK(test, d1_parse_bench_open());
    memset(zero, 0, sizeof zero);
    CHECK_EQ_U64(test, push(503, error_body("internal error", "7500"), &done), OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_MEM(test, &done, sizeof done, zero, sizeof zero);
    CHECK_EQ_U64(test, push(HTTP_SERVER, "<html>", &done), OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, bench_total(), 1);
}

static void t_an_unreadable_client_error_is_a_bad_answer(ctest_t *test) {
    d1_done_change done;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, push(HTTP_BAD, "<html>", &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, push(HTTP_BAD, "[1]", &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, push(HTTP_BAD, "{\"errors\":[{\"code\":7500,", &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_total(), 1);
}

static void t_refused_credentials_and_limits_read_no_body(ctest_t *test) {
    d1_done_change done;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, push(401, "{", &done), OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, push(403, "{", &done), OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, push(429, "{", &done), OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, push(302, "{", &done), OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, push(0, "{", &done), OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_total(), 1);
}

static void t_manage_token_by_template_only(ctest_t *test) {
    d1_done_change done;
    outcall_result result;
    const char *token = "f0e1d2c3b4a5968778695a4b3c2d1e0f";
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, push(HTTP_BAD, error_body("UNIQUE constraint failed: reservations.manage_token f0e1d2c3b4a5968778695a4b3c2d1e0f", "7500"),
                            &done),
                 OUTCALL_OUTCOME_OK);
    CHECK(test, failed_with(&done, "website: manage token clash"));
    CHECK(test, bench_result(&result));
    CHECK(test, !d1_parse_fx_contains(&result, sizeof result, token));
    CHECK(test, !d1_parse_fx_contains(&result, sizeof result, "f0e1"));
}

CTEST_SUITE("d1_parse_push", {"a_write_that_changed_a_row_is_applied", t_a_write_that_changed_a_row_is_applied},
            {"a_write_that_changed_nothing_is_unsure", t_a_write_that_changed_nothing_is_unsure},
            {"each_constraint_fails_the_change_at_400_and_at_500", t_each_constraint_fails_the_change_at_400_and_at_500},
            {"a_primary_key_clash_of_a_booking_is_unsure_at_400_and_at_500",
             t_a_primary_key_clash_of_a_booking_is_unsure_at_400_and_at_500},
            {"another_client_error_fails_with_its_code_only", t_another_client_error_fails_with_its_code_only},
            {"another_server_error_is_unreachable_and_judges_nothing",
             t_another_server_error_is_unreachable_and_judges_nothing},
            {"an_unreadable_client_error_is_a_bad_answer", t_an_unreadable_client_error_is_a_bad_answer},
            {"refused_credentials_and_limits_read_no_body", t_refused_credentials_and_limits_read_no_body},
            {"manage_token_by_template_only", t_manage_token_by_template_only})
