#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { BODY_ROOM = 16384, TABLE_PARTY_ARRIVAL_NOTES = 15, ARRIVAL_LATE = 1335, PARTY_FIVE = 5 };

static const int64_t cancel_at_utc = 1796497200;
static const int64_t cursor_ms = 1796119500250;
static const char resv_a_json[] = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";

static char g_body[BODY_ROOM];

static const char *body_of(const char *sql, const char *params) {
    core_buf_t body;
    (void)core_buf_init(&body, g_body, sizeof g_body);
    core_buf_put_str(&body, d1fx_str("{\"sql\":\""));
    core_buf_put_str(&body, d1fx_str(sql));
    core_buf_put_str(&body, d1fx_str("\",\"params\":["));
    core_buf_put_str(&body, d1fx_str(params));
    core_buf_put_str(&body, d1fx_str("]}"));
    return g_body;
}

static void expect_body(ctest_t *t, const club_request_t *request, const char *sql, const char *params) {
    const char *want = body_of(sql, params);
    CHECK_EQ_MEM(t, request->body.ptr, request->body.len, want, strlen(want));
}

static club_net_wanted_t page_wanted(uint16_t operation, uint16_t page, const char *after) {
    d1_arg_page_t arg;
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    arg.flags = D1_PAGE_GAPS_OK;
    if (after != NULL) d1fx_id(after, arg.after_row);
    return d1fx_wanted(operation, &arg, sizeof arg);
}

static club_net_wanted_t change_wanted(uint16_t operation, uint32_t change, uint8_t rounds) {
    resv_outbound_t outbound;
    d1_arg_change_t arg;
    memset(&arg, 0, sizeof arg);
    if (resv_outbound(d1fx_resv(), d1fx_texts(), change, &outbound)) (void)d1wire_change_arg(&outbound, rounds, &arg);
    return d1fx_wanted(operation, &arg, sizeof arg);
}

static resv_request_t request_of(uint8_t kind, const char *resv, uint8_t fields, uint8_t texts) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    if (resv != NULL) d1fx_id(resv, request.resv);
    request.at_utc = cancel_at_utc;
    request.person = D1FX_PERSON;
    request.kind = kind;
    request.fields = fields;
    request.texts = texts;
    if ((fields & RESV_F_TABLE) != 0) memcpy(request.table, "C7", 2);
    if ((fields & RESV_F_PARTY) != 0) request.party = PARTY_FIVE;
    if ((fields & RESV_F_ARRIVAL) != 0) request.arrival_min = ARRIVAL_LATE;
    return request;
}

static uint32_t prepared_change(uint8_t kind, uint8_t fields, uint8_t texts, const char *const text[5]) {
    resv_request_t request = request_of(kind, d1fx_resv_a, fields, texts);
    d1fx_reset();
    if (!d1fx_prepare()) return 0;
    if (!d1fx_put_resv(d1fx_resv_a, d1fx_event_a, kind == RESV_REINSTATE ? RESV_CANCELLED : RESV_ACTIVE)) return 0;
    return d1fx_request(&request, text);
}

static void t_page_zero_pulls_bind_one_empty_string(ctest_t *t) {
    const uint16_t ops[3] = {D1_OP_RESV_ALL, D1_OP_SERIES, D1_OP_EVENTS};
    const char *sql[3] = {d1fx_sql_resv_all, d1fx_sql_series, d1fx_sql_events};
    club_request_t request;
    d1fx_reset();
    for (size_t pos = 0; pos < 3; pos++) {
        club_net_wanted_t wanted = page_wanted(ops[pos], 0, d1fx_resv_b);
        CHECK(t, d1fx_build(&wanted, &request));
        expect_body(t, &request, sql[pos], "\"\"");
    }
}

static void t_later_pages_bind_the_last_row_id(ctest_t *t) {
    club_net_wanted_t wanted = page_wanted(D1_OP_EVENTS, 3, d1fx_event_b);
    club_request_t request;
    d1fx_reset();
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_events, "\"11111111-2222-4333-8444-000000000002\"");
}

static void t_changed_page_zero_binds_the_key_twice_and_an_empty_id(ctest_t *t) {
    d1_arg_changed_t arg;
    club_net_wanted_t wanted;
    club_request_t request;
    d1fx_reset();
    memset(&arg, 0, sizeof arg);
    arg.from_ms = cursor_ms - 120000;
    d1fx_id(d1fx_resv_b, arg.from_id);
    wanted = d1fx_wanted(D1_OP_RESV_CHANGED, &arg, sizeof arg);
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_resv_changed, "\"2026-12-01T10:03:00.250\",\"2026-12-01T10:03:00.250\",\"\"");
    arg.from_ms = 0;
    wanted = d1fx_wanted(D1_OP_RESV_CHANGED, &arg, sizeof arg);
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_resv_changed, "\"\",\"\",\"\"");
}

static void t_changed_later_pages_continue_after_the_last_key_and_id(ctest_t *t) {
    d1_arg_changed_t arg;
    club_net_wanted_t wanted;
    club_request_t request;
    d1fx_reset();
    memset(&arg, 0, sizeof arg);
    arg.from_ms = cursor_ms;
    arg.page = 2;
    d1fx_id(d1fx_resv_b, arg.from_id);
    wanted = d1fx_wanted(D1_OP_RESV_CHANGED, &arg, sizeof arg);
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_resv_changed,
                "\"2026-12-01T10:05:00.250\",\"2026-12-01T10:05:00.250\",\"2b7e1516-28ae-4d2a-9f15-88094f3c4a02\"");
}

static bool put_mirror(const char *const *ids, size_t count) {
    for (size_t pos = 0; pos < count; pos++) {
        if (!d1fx_put_resv(ids[pos], d1fx_event_a, RESV_ACTIVE)) return false;
    }
    return true;
}

static club_net_wanted_t missing_wanted(const char *after, const char *upto, bool from_lowest) {
    d1_arg_missing_t arg;
    memset(&arg, 0, sizeof arg);
    if (after != NULL) d1fx_id(after, arg.after);
    d1fx_id(upto, arg.upto);
    arg.from_lowest = from_lowest;
    arg.count = 2;
    return d1fx_wanted(D1_OP_RESV_MISSING, &arg, sizeof arg);
}

static void t_missing_binds_the_mirror_ids_in_range_as_one_json_array(ctest_t *t) {
    const char *ids[4] = {"10000000-0000-4000-8000-000000000001", "20000000-0000-4000-8000-000000000002",
                          "30000000-0000-4000-8000-000000000003", "40000000-0000-4000-8000-000000000004"};
    club_net_wanted_t wanted;
    club_request_t request;
    d1fx_reset();
    CHECK(t, put_mirror(ids, 4));
    wanted = missing_wanted(ids[0], ids[2], false);
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_missing,
                "\"[\\\"20000000-0000-4000-8000-000000000002\\\",\\\"30000000-0000-4000-8000-000000000003\\\"]\"");
    CHECK_EQ_MEM(t, request.authorization.ptr, request.authorization.len, "Bearer example-token-not-real",
                 strlen("Bearer example-token-not-real"));
    wanted = missing_wanted(ids[3], ids[1], true);
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_missing,
                "\"[\\\"10000000-0000-4000-8000-000000000001\\\",\\\"20000000-0000-4000-8000-000000000002\\\"]\"");
}

static void t_missing_with_no_mirror_id_in_range_builds_nothing(ctest_t *t) {
    const char *ids[1] = {"10000000-0000-4000-8000-000000000001"};
    club_net_wanted_t wanted;
    club_request_t request;
    d1fx_reset();
    CHECK(t, put_mirror(ids, 1));
    wanted = missing_wanted(ids[0], "f0000000-0000-4000-8000-000000000001", false);
    CHECK(t, !d1fx_build(&wanted, &request));
    wanted = missing_wanted(NULL, "00000000-0000-4000-8000-000000000001", true);
    CHECK(t, !d1fx_build(&wanted, &request));
}

static void t_missing_takes_at_most_128_ids(ctest_t *t) {
    static char ids[130][37];
    static const char *views[130];
    club_net_wanted_t wanted;
    club_request_t request;
    d1fx_reset();
    for (size_t pos = 0; pos < 130; pos++) {
        memcpy(ids[pos], "a0000000-0000-4000-8000-000000000000", 37);
        ids[pos][33] = (char)('0' + pos / 100);
        ids[pos][34] = (char)('0' + pos / 10 % 10);
        ids[pos][35] = (char)('0' + pos % 10);
        views[pos] = ids[pos];
    }
    CHECK(t, put_mirror(views, 130));
    wanted = missing_wanted(NULL, "ffffffff-ffff-4fff-bfff-ffffffffffff", true);
    CHECK(t, d1fx_build(&wanted, &request));
    CHECK(t, d1fx_contains(request.body.ptr, request.body.len, "a0000000-0000-4000-8000-000000000127"));
    CHECK(t, !d1fx_contains(request.body.ptr, request.body.len, "a0000000-0000-4000-8000-000000000128"));
}

static void t_check_binds_the_reservation_id(ctest_t *t) {
    const char *texts[5] = {NULL, NULL, NULL, "Тиха маса", NULL};
    uint32_t change = prepared_change(RESV_UPDATE, RESV_F_NOTES, RESV_T_NOTES, texts);
    club_net_wanted_t wanted = change_wanted(D1_OP_CHECK, change, 0);
    club_request_t request;
    CHECK(t, change != 0);
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_check, resv_a_json);
}

static const char *update_params(uint8_t fields) {
    static char params[512];
    core_buf_t out;
    (void)core_buf_init(&out, params, sizeof params);
    core_buf_put_str(&out, d1fx_str((fields & RESV_F_TABLE) != 0 ? "1,\"C7\"," : "0,null,"));
    core_buf_put_str(&out, d1fx_str((fields & RESV_F_PARTY) != 0 ? "1,5," : "0,null,"));
    core_buf_put_str(&out, d1fx_str((fields & RESV_F_ARRIVAL) != 0 ? "1,\"22:15\"," : "0,null,"));
    core_buf_put_str(&out, d1fx_str((fields & RESV_F_NOTES) != 0 ? "1,\"Тиха маса\"," : "0,null,"));
    core_buf_put_str(&out, d1fx_str(resv_a_json));
    return params;
}

static void t_update_binds_a_flag_and_value_for_each_field_subset(ctest_t *t) {
    const char *texts[5] = {NULL, NULL, NULL, "Тиха маса", NULL};
    for (uint8_t fields = 1; fields <= TABLE_PARTY_ARRIVAL_NOTES; fields++) {
        uint8_t with_notes = (fields & RESV_F_NOTES) != 0 ? RESV_T_NOTES : 0;
        uint32_t change = prepared_change(RESV_UPDATE, fields, with_notes, with_notes != 0 ? texts : NULL);
        club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change, 0);
        club_request_t request;
        CHECK(t, change != 0);
        CHECK(t, d1fx_build(&wanted, &request));
        expect_body(t, &request, d1fx_sql_update, update_params(fields));
    }
}

static void t_update_that_clears_the_notes_binds_null(ctest_t *t) {
    uint32_t change = prepared_change(RESV_UPDATE, RESV_F_NOTES, 0, NULL);
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change, 1);
    club_request_t request;
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_update, "0,null,0,null,0,null,1,null,\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"");
}

static void t_cancel_is_the_contract_example_byte_for_byte(ctest_t *t) {
    const char *texts[5] = {NULL, NULL, NULL, NULL, "Guest called"};
    uint32_t change = prepared_change(RESV_CANCEL, RESV_F_STATUS, RESV_T_REASON, texts);
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change, 0);
    club_request_t request;
    const char *body = "{\"sql\":\"UPDATE reservations SET status = 'cancelled', cancelled_at = ?, cancellation_reason "
                       "= ?, updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = "
                       "'active'\",\"params\":[\"2026-12-05T19:00:00Z\",\"Guest called\",\"2b7e1516-28ae-4d2a-9f15-"
                       "88094f3c4a01\"]}";
    CHECK(t, d1fx_build(&wanted, &request));
    CHECK_EQ_MEM(t, request.body.ptr, request.body.len, body, strlen(body));
    CHECK_EQ_MEM(t, request.path.ptr, request.path.len,
                 "/client/v4/accounts/0123456789abcdef0123456789abcdef/d1/database/"
                 "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b/query",
                 107);
}

static void t_reinstate_binds_only_the_id(ctest_t *t) {
    uint32_t change = prepared_change(RESV_REINSTATE, RESV_F_STATUS, 0, NULL);
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change, 0);
    club_request_t request;
    CHECK(t, change != 0);
    CHECK(t, d1fx_build(&wanted, &request));
    expect_body(t, &request, d1fx_sql_reinstate, resv_a_json);
}

CTEST_SUITE("d1wire_build", {"page_zero_pulls_bind_one_empty_string", t_page_zero_pulls_bind_one_empty_string},
            {"later_pages_bind_the_last_row_id", t_later_pages_bind_the_last_row_id},
            {"changed_page_zero_binds_the_key_twice_and_an_empty_id",
             t_changed_page_zero_binds_the_key_twice_and_an_empty_id},
            {"changed_later_pages_continue_after_the_last_key_and_id",
             t_changed_later_pages_continue_after_the_last_key_and_id},
            {"missing_binds_the_mirror_ids_in_range_as_one_json_array",
             t_missing_binds_the_mirror_ids_in_range_as_one_json_array},
            {"missing_with_no_mirror_id_in_range_builds_nothing", t_missing_with_no_mirror_id_in_range_builds_nothing},
            {"missing_takes_at_most_128_ids", t_missing_takes_at_most_128_ids},
            {"check_binds_the_reservation_id", t_check_binds_the_reservation_id},
            {"update_binds_a_flag_and_value_for_each_field_subset",
             t_update_binds_a_flag_and_value_for_each_field_subset},
            {"update_that_clears_the_notes_binds_null", t_update_that_clears_the_notes_binds_null},
            {"cancel_is_the_contract_example_byte_for_byte", t_cancel_is_the_contract_example_byte_for_byte},
            {"reinstate_binds_only_the_id", t_reinstate_binds_only_the_id})
