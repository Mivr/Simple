#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum { TABLE_PARTY_ARRIVAL_NOTES = 15, ARRIVAL_LATE = 1335, PARTY_FIVE = 5, MIRROR_IDS = 130, ID_ROOM = 37 };

static const int64_t cursor_ms = 1796119500250;
static const char resv_a_json[] = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";
static const char quiet_table[] = "Тиха маса";

static d1_arg_page page_arg(uint16_t page, const char *after) {
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    arg.flags = D1_PAGE_GAPS_OK;
    if (after != NULL) d1_request_fx_id(after, arg.after_row);
    return arg;
}

static uint32_t prepared_change(uint8_t kind, uint8_t fields, const char *const texts[BENCH_TEXT_FIELDS]) {
    reservations_requested request = fx_request(kind, fx_resv_a, fields);
    if ((fields & RESERVATIONS_CHANGE_TABLE) != 0) memcpy(request.table, "C7", 2);
    if ((fields & RESERVATIONS_CHANGE_PARTY) != 0) request.party = PARTY_FIVE;
    if ((fields & RESERVATIONS_CHANGE_ARRIVAL) != 0) request.arrival_min = ARRIVAL_LATE;
    return fx_prepared(&request, texts);
}

static void t_page_zero_pulls_bind_one_empty_string(ctest_t *test) {
    const uint16_t ops[3] = {D1_OP_RESV_ALL, D1_OP_SERIES, D1_OP_EVENTS};
    const char *sql[3] = {fx_sql_resv_all, fx_sql_series, fx_sql_events};
    CHECK(test, d1_request_bench_open());
    for (size_t place = 0; place < 3; place++) {
        d1_arg_page arg = page_arg(0, fx_resv_b);
        bench_sent sent;
        CHECK(test, d1_request_bench_built(ops[place], &arg, &sent));
        CHECK(test, bench_body_is(&sent, sql[place], "\"\""));
    }
}

static void t_later_pages_bind_the_last_row_id(ctest_t *test) {
    d1_arg_page arg = page_arg(3, fx_event_b);
    bench_sent sent;
    CHECK(test, d1_request_bench_open());
    CHECK(test, d1_request_bench_built(D1_OP_EVENTS, &arg, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_events, "\"11111111-2222-4333-8444-000000000002\""));
}

static void t_changed_page_zero_binds_the_key_twice_and_an_empty_id(ctest_t *test) {
    d1_arg_changed arg;
    bench_sent sent;
    CHECK(test, d1_request_bench_open());
    memset(&arg, 0, sizeof arg);
    arg.from_ms = cursor_ms - 120000;
    d1_request_fx_id(fx_resv_b, arg.from_id);
    CHECK(test, d1_request_bench_built(D1_OP_RESV_CHANGED, &arg, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_resv_changed, "\"2026-12-01T10:03:00.250\",\"2026-12-01T10:03:00.250\",\"\""));
    arg.from_ms = 0;
    CHECK(test, d1_request_bench_built(D1_OP_RESV_CHANGED, &arg, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_resv_changed, "\"\",\"\",\"\""));
}

static void t_changed_later_pages_continue_after_the_last_key_and_id(ctest_t *test) {
    d1_arg_changed arg;
    bench_sent sent;
    CHECK(test, d1_request_bench_open());
    memset(&arg, 0, sizeof arg);
    arg.from_ms = cursor_ms;
    arg.page = 2;
    d1_request_fx_id(fx_resv_b, arg.from_id);
    CHECK(test, d1_request_bench_built(D1_OP_RESV_CHANGED, &arg, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_resv_changed,
                           "\"2026-12-01T10:05:00.250\",\"2026-12-01T10:05:00.250\",\"2b7e1516-28ae-4d2a-9f15-88094f3c4a02\""));
}

static bool put_mirror(const char *const *ids, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (!fx_mirror(ids[place], fx_event_a, RESERVATIONS_STATUS_ACTIVE)) return false;
    }
    return true;
}

static d1_arg_missing missing_arg(const char *after, const char *upto, bool from_lowest) {
    d1_arg_missing arg;
    memset(&arg, 0, sizeof arg);
    if (after != NULL) d1_request_fx_id(after, arg.after);
    d1_request_fx_id(upto, arg.upto);
    arg.from_lowest = from_lowest;
    arg.count = 2;
    return arg;
}

static void t_missing_binds_the_mirror_ids_in_range_as_one_json_array(ctest_t *test) {
    const char *ids[4] = {"10000000-0000-4000-8000-000000000001", "20000000-0000-4000-8000-000000000002",
                          "30000000-0000-4000-8000-000000000003", "40000000-0000-4000-8000-000000000004"};
    d1_arg_missing arg = missing_arg(ids[0], ids[2], false);
    bench_sent sent;
    CHECK(test, d1_request_bench_open());
    CHECK(test, put_mirror(ids, 4));
    CHECK(test, d1_request_bench_built(D1_OP_RESV_MISSING, &arg, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_missing,
                           "\"[\\\"20000000-0000-4000-8000-000000000002\\\",\\\"30000000-0000-4000-8000-000000000003\\\"]\""));
    CHECK_EQ_MEM(test, sent.auth.ptr, sent.auth.len, "Bearer example-token-not-real", strlen("Bearer example-token-not-real"));
    arg = missing_arg(ids[3], ids[1], true);
    CHECK(test, d1_request_bench_built(D1_OP_RESV_MISSING, &arg, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_missing,
                           "\"[\\\"10000000-0000-4000-8000-000000000001\\\",\\\"20000000-0000-4000-8000-000000000002\\\"]\""));
}

static void t_missing_with_no_mirror_id_in_range_builds_nothing(ctest_t *test) {
    const char *ids[1] = {"10000000-0000-4000-8000-000000000001"};
    d1_arg_missing arg = missing_arg(ids[0], "f0000000-0000-4000-8000-000000000001", false);
    CHECK(test, d1_request_bench_open());
    CHECK(test, put_mirror(ids, 1));
    CHECK(test, d1_request_bench_go(D1_OP_RESV_MISSING, &arg) == EVTEST_OK);
    CHECK(test, d1_request_bench_refused());
    arg = missing_arg(NULL, "00000000-0000-4000-8000-000000000001", true);
    CHECK(test, d1_request_bench_go(D1_OP_RESV_MISSING, &arg) == EVTEST_OK);
    CHECK(test, d1_request_bench_refused());
}

static void t_missing_takes_at_most_128_ids(ctest_t *test) {
    static char ids[MIRROR_IDS][ID_ROOM];
    static const char *views[MIRROR_IDS];
    d1_arg_missing arg = missing_arg(NULL, "ffffffff-ffff-4fff-bfff-ffffffffffff", true);
    bench_sent sent;
    CHECK(test, d1_request_bench_open());
    for (size_t place = 0; place < MIRROR_IDS; place++) {
        memcpy(ids[place], d1_request_fx_numbered_id("a0000000-0000-4000-8000-000000000", place), ID_ROOM);
        views[place] = ids[place];
    }
    CHECK(test, put_mirror(views, MIRROR_IDS));
    CHECK(test, d1_request_bench_built(D1_OP_RESV_MISSING, &arg, &sent));
    CHECK(test, fx_contains(sent.body.ptr, sent.body.len, "a0000000-0000-4000-8000-000000000127"));
    CHECK(test, !fx_contains(sent.body.ptr, sent.body.len, "a0000000-0000-4000-8000-000000000128"));
}

static void t_check_binds_the_reservation_id(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {NULL, NULL, NULL, quiet_table, NULL};
    uint32_t change = prepared_change(RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_NOTES, texts);
    bench_sent sent;
    CHECK(test, change != 0);
    CHECK(test, fx_change_built(D1_OP_CHECK, change, 0, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_check, resv_a_json));
}

static const char *update_params(uint8_t fields) {
    static char params[512];
    core_buf_t out;
    (void)core_buf_init(&out, params, sizeof params - 1);
    core_buf_put_str(&out, fx_str((fields & RESERVATIONS_CHANGE_TABLE) != 0 ? "1,\"C7\"," : "0,null,"));
    core_buf_put_str(&out, fx_str((fields & RESERVATIONS_CHANGE_PARTY) != 0 ? "1,5," : "0,null,"));
    core_buf_put_str(&out, fx_str((fields & RESERVATIONS_CHANGE_ARRIVAL) != 0 ? "1,\"22:15\"," : "0,null,"));
    core_buf_put_str(&out, fx_str((fields & RESERVATIONS_CHANGE_NOTES) != 0 ? "1,\"Тиха маса\"," : "0,null,"));
    core_buf_put_str(&out, fx_str(resv_a_json));
    params[core_buf_len(&out)] = '\0';
    return params;
}

static void t_update_binds_a_flag_and_value_for_each_field_subset(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {NULL, NULL, NULL, quiet_table, NULL};
    for (uint8_t fields = 1; fields <= TABLE_PARTY_ARRIVAL_NOTES; fields++) {
        bool notes = (fields & RESERVATIONS_CHANGE_NOTES) != 0;
        uint32_t change = prepared_change(RESERVATIONS_KIND_UPDATE, fields, notes ? texts : NULL);
        bench_sent sent;
        CHECK(test, change != 0);
        CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent));
        CHECK(test, bench_body_is(&sent, fx_sql_update, update_params(fields)));
    }
}

static void t_update_that_clears_the_notes_binds_null(ctest_t *test) {
    uint32_t change = prepared_change(RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_NOTES, NULL);
    bench_sent sent;
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 1, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_update, "0,null,0,null,0,null,1,null,\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\""));
}

static void t_cancel_is_the_contract_example_byte_for_byte(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {NULL, NULL, NULL, NULL, "Guest called"};
    uint32_t change = prepared_change(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, texts);
    bench_sent sent;
    const char *body = "{\"sql\":\"UPDATE reservations SET status = 'cancelled', cancelled_at = ?, cancellation_reason "
                       "= ?, updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = "
                       "'active'\",\"params\":[\"2026-12-05T19:00:00Z\",\"Guest called\",\"2b7e1516-28ae-4d2a-9f15-"
                       "88094f3c4a01\"]}";
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent));
    CHECK_EQ_MEM(test, sent.body.ptr, sent.body.len, body, strlen(body));
    CHECK_EQ_MEM(test, sent.path.ptr, sent.path.len,
                 "/client/v4/accounts/0123456789abcdef0123456789abcdef/d1/database/"
                 "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b/query",
                 107);
}

static void t_reinstate_binds_only_the_id(ctest_t *test) {
    uint32_t change = prepared_change(RESERVATIONS_KIND_REINSTATE, RESERVATIONS_CHANGE_STATUS, NULL);
    bench_sent sent;
    CHECK(test, change != 0);
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent));
    CHECK(test, bench_body_is(&sent, fx_sql_reinstate, resv_a_json));
}

CTEST_SUITE("d1_request_build", {"page_zero_pulls_bind_one_empty_string", t_page_zero_pulls_bind_one_empty_string},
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
