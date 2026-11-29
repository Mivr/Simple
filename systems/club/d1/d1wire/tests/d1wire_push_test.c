#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, HTTP_BAD = 400, HTTP_SERVER = 500, CONSTRAINTS = 6, ARRIVAL_LATE = 1335 };

static const int64_t at_utc = 1796497200;

static const char *const messages[CONSTRAINTS] = {
    "UNIQUE constraint failed: reservations.event_id, reservations.table_id: SQLITE_CONSTRAINT",
    "UNIQUE constraint failed: reservations.event_id, reservations.normalized_email",
    "UNIQUE constraint failed: reservations.manage_token", "FOREIGN KEY constraint failed",
    "CHECK constraint failed: party_size BETWEEN 1 AND 20", "NOT NULL constraint failed: reservations.name"};
static const char *const reasons[CONSTRAINTS] = {"website: table taken",        "website: guest already booked",
                                                 "website: manage token clash", "website: no such event",
                                                 "website: value refused",      "website: value missing"};

static char g_doc[1024];

static uint32_t waiting(uint8_t kind) {
    resv_request_t request;
    const char *texts[5] = {"Иван Пример", NULL, NULL, NULL, NULL};
    memset(&request, 0, sizeof request);
    request.at_utc = at_utc;
    request.person = D1FX_PERSON;
    request.kind = kind;
    request.fields = kind == RESV_BOOK ? RESV_F_BOOK : RESV_F_ARRIVAL;
    request.arrival_min = ARRIVAL_LATE;
    request.texts = kind == RESV_BOOK ? RESV_T_NAME : 0;
    if (kind == RESV_BOOK) {
        d1fx_id(d1fx_event_a, request.event);
        memcpy(request.table, "A1", 2);
        memcpy(request.lang, "bg", 2);
        request.party = 2;
    } else {
        d1fx_id(d1fx_resv_a, request.resv);
    }
    d1fx_reset();
    if (!d1fx_prepare() || !d1fx_put_resv(d1fx_resv_a, d1fx_event_a, RESV_ACTIVE)) return 0;
    d1fx_forget_commands();
    return d1fx_request(&request, texts);
}

static club_net_outcome_t push(uint32_t change, uint16_t status, const char *body, d1_done_change_t *done) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    resv_outbound_t outbound;
    d1_arg_change_t arg;
    club_net_wanted_t wanted;
    club_net_outcome_t outcome;
    memset(&arg, 0, sizeof arg);
    if (resv_outbound(d1fx_resv(), d1fx_texts(), change, &outbound)) (void)d1wire_change_arg(&outbound, 0, &arg);
    wanted = d1fx_wanted(D1_OP_PUSH, &arg, sizeof arg);
    outcome = d1fx_parse(&wanted, status, d1fx_str(body), raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static const char *error_body(const char *message, const char *code) {
    core_buf_t out;
    (void)core_buf_init(&out, g_doc, sizeof g_doc);
    core_buf_put_str(&out, d1fx_str("{\"result\":null,\"success\":false,\"errors\":[{\"code\":"));
    core_buf_put_str(&out, d1fx_str(code));
    core_buf_put_str(&out, d1fx_str(",\"message\":\""));
    core_buf_put_str(&out, d1fx_str(message));
    core_buf_put_str(&out, d1fx_str("\"},{\"code\":1,\"message\":\"CHECK constraint failed\"}],\"messages\":[]}"));
    return g_doc;
}

static bool failed_with(uint32_t change, const char *reason) {
    resv_outcome_t outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    memcpy(outcome.reason, reason, strlen(reason));
    return d1fx_n_commands() == 1 && d1fx_command_is(0, RESV_FAIL, &outcome, sizeof outcome);
}

static void t_a_write_that_changed_a_row_is_applied(ctest_t *t) {
    uint32_t change = waiting(RESV_UPDATE);
    d1_done_change_t done;
    resv_outcome_t applied;
    const char *body = "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"served_by\":\"x\",\"changes\":1,"
                       "\"last_row_id\":9}}],\"errors\":[],\"messages\":[],\"success\":true}";
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    CHECK_EQ_I64(t, push(change, HTTP_OK, body, &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_APPLIED);
    CHECK_EQ_U64(t, done.change, change);
    CHECK_EQ_U64(t, d1fx_n_commands(), 1);
    CHECK(t, d1fx_command_is(0, RESV_APPLY, &applied, sizeof applied));
    CHECK_EQ_U64(t, resv_change(d1fx_resv(), change)->state, RESV_CHANGE_APPLIED);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_write_that_changed_nothing_is_unsure(ctest_t *t) {
    uint32_t change = waiting(RESV_UPDATE);
    d1_done_change_t done;
    const char *zero = "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],\"success\":true}";
    const char *none = "{\"result\":[{\"results\":[],\"success\":true}],\"success\":true}";
    CHECK_EQ_I64(t, push(change, HTTP_OK, zero, &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_I64(t, push(change, HTTP_OK, none, &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
    CHECK_EQ_I64(t, push(change, HTTP_OK, "{\"result\":[{\"success\":true}],\"success\":false}", &done),
                 CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_NONE);
}

static void t_each_constraint_fails_the_change_at_400_and_at_500(ctest_t *t) {
    const uint16_t statuses[2] = {HTTP_BAD, HTTP_SERVER};
    for (size_t pos = 0; pos < CONSTRAINTS * 2; pos++) {
        uint32_t change = waiting(RESV_UPDATE);
        d1_done_change_t done;
        CHECK_EQ_I64(t, push(change, statuses[pos % 2], error_body(messages[pos / 2], "7500"), &done), CLUB_NET_OK);
        CHECK_EQ_U64(t, done.verdict, D1_DONE_FAILED);
        CHECK(t, failed_with(change, reasons[pos / 2]));
        CHECK_EQ_U64(t, d1fx_rejections(), 0);
    }
}

static void t_a_primary_key_clash_of_a_booking_is_unsure_at_400_and_at_500(ctest_t *t) {
    uint32_t change = waiting(RESV_BOOK);
    d1_done_change_t done;
    const char *body = error_body("UNIQUE constraint failed: reservations.id", "7500");
    CHECK_EQ_I64(t, push(change, HTTP_BAD, body, &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_I64(t, push(change, HTTP_SERVER, body, &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_UNSURE);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_another_client_error_fails_with_its_code_only(ctest_t *t) {
    uint32_t change = waiting(RESV_UPDATE);
    d1_done_change_t done;
    CHECK_EQ_I64(t, push(change, 409, error_body("no such table: Мила Примерова", "7500"), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_FAILED);
    CHECK(t, failed_with(change, "website: refused (code 7500)"));
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_another_server_error_is_unreachable_and_judges_nothing(ctest_t *t) {
    uint32_t change = waiting(RESV_UPDATE);
    d1_done_change_t done;
    uint8_t zero[sizeof done];
    memset(zero, 0, sizeof zero);
    CHECK_EQ_I64(t, push(change, 503, error_body("internal error", "7500"), &done), CLUB_NET_UNREACHABLE);
    CHECK_EQ_MEM(t, &done, sizeof done, zero, sizeof zero);
    CHECK_EQ_I64(t, push(change, HTTP_SERVER, "<html>", &done), CLUB_NET_UNREACHABLE);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_an_unreadable_client_error_is_a_bad_answer(ctest_t *t) {
    uint32_t change = waiting(RESV_UPDATE);
    d1_done_change_t done;
    CHECK_EQ_I64(t, push(change, HTTP_BAD, "<html>", &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, push(change, HTTP_BAD, "[1]", &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, push(change, HTTP_BAD, "{\"errors\":[{\"code\":7500,", &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_refused_credentials_and_limits_read_no_body(ctest_t *t) {
    uint32_t change = waiting(RESV_UPDATE);
    d1_done_change_t done;
    CHECK_EQ_I64(t, push(change, 401, "{", &done), CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_I64(t, push(change, 403, "{", &done), CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_I64(t, push(change, 429, "{", &done), CLUB_NET_LIMITED);
    CHECK_EQ_I64(t, push(change, 302, "{", &done), CLUB_NET_REFUSED);
    CHECK_EQ_I64(t, push(change, 0, "{", &done), CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

CTEST_SUITE("d1wire_push", {"a_write_that_changed_a_row_is_applied", t_a_write_that_changed_a_row_is_applied},
            {"a_write_that_changed_nothing_is_unsure", t_a_write_that_changed_nothing_is_unsure},
            {"each_constraint_fails_the_change_at_400_and_at_500", t_each_constraint_fails_the_change_at_400_and_at_500},
            {"a_primary_key_clash_of_a_booking_is_unsure_at_400_and_at_500",
             t_a_primary_key_clash_of_a_booking_is_unsure_at_400_and_at_500},
            {"another_client_error_fails_with_its_code_only", t_another_client_error_fails_with_its_code_only},
            {"another_server_error_is_unreachable_and_judges_nothing",
             t_another_server_error_is_unreachable_and_judges_nothing},
            {"an_unreadable_client_error_is_a_bad_answer", t_an_unreadable_client_error_is_a_bad_answer},
            {"refused_credentials_and_limits_read_no_body", t_refused_credentials_and_limits_read_no_body})
