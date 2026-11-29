#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, GUEST_TEXTS = 5, STATUSES = 3, ARRIVAL_LATE = 1335 };

static const int64_t at_utc = 1796497200;
static const char resv_a_json[] = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";
static const char *const guest[GUEST_TEXTS] = {"Мила", "Примерова", "+000 000 000 001", "mila@example.com",
                                               "сцената"};

static char g_doc[2048];

static uint32_t waiting_update(void) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    d1fx_id(d1fx_resv_a, request.resv);
    request.at_utc = at_utc;
    request.person = D1FX_PERSON;
    request.kind = RESV_UPDATE;
    request.fields = RESV_F_ARRIVAL;
    request.arrival_min = ARRIVAL_LATE;
    d1fx_reset();
    if (!d1fx_prepare() || !d1fx_put_resv(d1fx_resv_a, d1fx_event_a, RESV_ACTIVE)) return 0;
    d1fx_forget_commands();
    return d1fx_request(&request, NULL);
}

static bool holds_guest_text(const void *bytes, size_t count) {
    for (size_t pos = 0; pos < GUEST_TEXTS; pos++) {
        if (d1fx_contains(bytes, count, guest[pos])) return true;
    }
    return d1fx_contains(bytes, count, "no such column");
}

static bool reasons_hold_guest_text(void) {
    for (size_t pos = 0; pos < d1fx_n_commands(); pos++) {
        const ev_t *command = d1fx_command_at(pos);
        if (command->h.type == RESV_FAIL && holds_guest_text(command->p.b, sizeof command->p.b)) return true;
    }
    return false;
}

static club_net_outcome_t answer(uint16_t operation, uint32_t change, uint16_t status, core_str_t body, uint8_t *done) {
    resv_outbound_t outbound;
    d1_arg_change_t arg;
    club_net_wanted_t wanted;
    memset(&arg, 0, sizeof arg);
    if (resv_outbound(d1fx_resv(), d1fx_texts(), change, &outbound)) (void)d1wire_change_arg(&outbound, 0, &arg);
    wanted = d1fx_wanted(operation, &arg, sizeof arg);
    return d1fx_parse(&wanted, status, body, done);
}

static const char *error_with_guest_text(const char *constraint) {
    core_buf_t out;
    (void)core_buf_init(&out, g_doc, sizeof g_doc);
    core_buf_put_str(&out, d1fx_str("{\"success\":false,\"errors\":[{\"code\":7500,\"message\":\""));
    core_buf_put_str(&out, d1fx_str(constraint));
    core_buf_put_str(&out, d1fx_str(": no such column Мила Примерова, +000 000 000 001, mila@example.com, "
                                    "сцената\"}]}"));
    return g_doc;
}

static void t_no_failure_reason_or_done_byte_holds_guest_text_from_an_error(ctest_t *t) {
    const char *constraints[STATUSES] = {"FOREIGN KEY constraint failed", "UNIQUE constraint failed: reservations.id",
                                         "CHECK constraint failed"};
    const uint16_t statuses[STATUSES] = {400, 409, 500};
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    for (size_t pos = 0; pos < STATUSES; pos++) {
        uint32_t change = waiting_update();
        CHECK(t, change != 0);
        CHECK_EQ_I64(t, answer(D1_OP_PUSH, change, statuses[pos], d1fx_str(error_with_guest_text(constraints[pos])), done),
                     CLUB_NET_OK);
        CHECK_EQ_U64(t, d1fx_count_type(RESV_FAIL), 1);
        CHECK(t, !reasons_hold_guest_text());
        CHECK(t, !holds_guest_text(done, sizeof done));
        CHECK(t, !holds_guest_text(resv_change(d1fx_resv(), change)->reason, RESV_REASON_BYTES));
    }
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_no_failure_reason_or_done_byte_holds_guest_text_from_a_row(ctest_t *t) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    d1fx_row_t row = d1fx_resv_row(resv_a_json);
    uint32_t change = waiting_update();
    row.value[D1FX_COL_STATUS] = "\"cancelled\"";
    row.value[D1FX_COL_REASON] = "\"Мила Примерова, +000 000 000 001\"";
    CHECK_EQ_I64(t, answer(D1_OP_CHECK, change, HTTP_OK, d1fx_answer(&row, 1), done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done[0], D1_DONE_FAILED);
    CHECK_EQ_U64(t, d1fx_count_type(RESV_FAIL), 1);
    CHECK(t, !reasons_hold_guest_text());
    CHECK(t, !holds_guest_text(done, sizeof done));
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_no_done_byte_holds_guest_text_from_a_pull(ctest_t *t) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    d1fx_row_t row = d1fx_changed_row(resv_a_json, "\"2026-12-01T10:05:00.250\"");
    uint8_t arg[CLUB_NET_ARG_BYTES];
    club_net_wanted_t wanted;
    memset(arg, 0, sizeof arg);
    wanted = d1fx_wanted(D1_OP_RESV_CHANGED, arg, sizeof arg);
    CHECK(t, waiting_update() != 0);
    CHECK_EQ_I64(t, d1fx_parse(&wanted, HTTP_OK, d1fx_answer(&row, 1), done), CLUB_NET_OK);
    CHECK(t, !holds_guest_text(done, sizeof done));
    CHECK(t, !holds_guest_text(d1fx_session(), sizeof(d1wire_session_t)));
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

CTEST_SUITE("d1wire_guest",
            {"no_failure_reason_or_done_byte_holds_guest_text_from_an_error",
             t_no_failure_reason_or_done_byte_holds_guest_text_from_an_error},
            {"no_failure_reason_or_done_byte_holds_guest_text_from_a_row",
             t_no_failure_reason_or_done_byte_holds_guest_text_from_a_row},
            {"no_done_byte_holds_guest_text_from_a_pull", t_no_done_byte_holds_guest_text_from_a_pull})
