#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/joint/tests/d1joint.h"

enum {
    COLD_EXCHANGES = 5,
    UPDATE_TAG = 6,
    CANCEL_TAG = 8,
    REINSTATE_TAG = 13,
    LOST_TAG = 9,
    BOOK_EVENT_TAG = 20,
    NEW_PARTY = 5,
    LOST_PARTY = 3,
    PUSH_AT = DJ_NOW + 10,
    PULL_AT = DJ_NOW + 70
};

static const char k_new_notes[] = "Нова бележка: две деца и количка";
static const char k_cancel_reason[] = "Отказ по телефона";
static const char *const k_guest[RESV_TEXT_FIELDS] = {"Нова Гостенка", "+000 000 0099", "Guest.Booker+club@Example.com",
                                                      "Първо посещение", NULL};

static bool cold_start(void) {
    if (!dj_open(DJ_CONFIG_FULL)) return false;
    dj_seed();
    return dj_tick(DJ_NOW) == COLD_EXCHANGES;
}

static bool pushed_and_pulled(ctest_t *t, uint32_t change) {
    CHECK(t, change != 0);
    CHECK_EQ_U64(t, dj_change_state(change), RESV_CHANGE_WAITING);
    CHECK_EQ_U64(t, dj_tick(PUSH_AT), 2);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_CHECK], 1);
    CHECK_EQ_U64(t, dj_change_state(change), RESV_CHANGE_APPLIED);
    CHECK_EQ_U64(t, dj_site.writes, 1);
    CHECK_EQ_U64(t, dj_tick(PULL_AT), 1);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES + 3);
    CHECK_EQ_U64(t, dj_site.errors, 0);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK(t, dj_quiet());
    return true;
}

static void t_an_update_is_written_and_confirmed(ctest_t *t) {
    uint32_t change;
    dj_row_t *row;
    CHECK(t, cold_start());
    change = dj_request_update(UPDATE_TAG, RESV_F_PARTY | RESV_F_TABLE | RESV_F_NOTES, NEW_PARTY, "T77", k_new_notes);
    CHECK(t, pushed_and_pulled(t, change));
    row = dj_row_of(UPDATE_TAG);
    CHECK_EQ_I64(t, row->party, NEW_PARTY);
    CHECK_EQ_STR(t, row->table, "T77");
    CHECK_EQ_STR(t, row->text[RESV_TEXT_NOTES - 1], k_new_notes);
    CHECK_EQ_I64(t, row->updated_ms, (int64_t)PUSH_AT * 1000);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_UPDATE], 1);
}

static void t_a_cancel_is_written_and_confirmed(ctest_t *t) {
    uint32_t change;
    dj_row_t *row;
    CHECK(t, cold_start());
    change = dj_request_cancel(CANCEL_TAG, k_cancel_reason);
    CHECK(t, pushed_and_pulled(t, change));
    row = dj_row_of(CANCEL_TAG);
    CHECK(t, row->cancelled);
    CHECK_EQ_I64(t, row->cancelled_ms, (int64_t)DJ_NOW * 1000);
    CHECK_EQ_STR(t, row->text[RESV_TEXT_REASON - 1], k_cancel_reason);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_CANCEL], 1);
}

static void t_a_reinstate_is_written_and_confirmed(ctest_t *t) {
    uint32_t change;
    dj_row_t *row;
    CHECK(t, cold_start());
    CHECK(t, dj_row_of(REINSTATE_TAG)->cancelled);
    change = dj_request_reinstate(REINSTATE_TAG);
    CHECK(t, pushed_and_pulled(t, change));
    row = dj_row_of(REINSTATE_TAG);
    CHECK(t, !row->cancelled);
    CHECK_EQ_I64(t, row->cancelled_ms, 0);
    CHECK_EQ_STR(t, row->text[RESV_TEXT_REASON - 1], "");
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_REINSTATE], 1);
}

static void t_a_booking_is_inserted_and_confirmed(ctest_t *t) {
    const resv_change_t *entry;
    dj_row_t *row;
    uint32_t change;
    CHECK(t, cold_start());
    change = dj_request_book(BOOK_EVENT_TAG, "B01", k_guest);
    entry = resv_change(dj_resv(), change);
    CHECK(t, entry != NULL);
    CHECK(t, pushed_and_pulled(t, change));
    row = dj_row_by_id(entry->request.resv);
    CHECK(t, row != NULL);
    CHECK_EQ_U64(t, dj_live_rows(), DJ_RESERVATIONS + 1);
    CHECK_EQ_STR(t, row->table, "B01");
    CHECK_EQ_STR(t, row->arrival, "21:30");
    CHECK_EQ_STR(t, row->lang, "bg");
    CHECK_EQ_STR(t, row->normalized, "guest.booker@example.com");
    CHECK_EQ_U64(t, strlen(row->token), D1_TOKEN_TEXT_BYTES);
    CHECK_EQ_STR(t, row->text[RESV_TEXT_NAME - 1], k_guest[0]);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_BOOK], 1);
}

static void t_a_refused_booking_ends_failed_with_the_website_reason(ctest_t *t) {
    dj_row_t *outside;
    uint32_t change;
    CHECK(t, cold_start());
    outside = &dj_site.rows[dj_site.n_rows++];
    *outside = dj_site.rows[0];
    dj_id(DJ_KIND_CLASS_ROW, 90, outside->ident);
    dj_id(DJ_KIND_CLASS_EVENT, BOOK_EVENT_TAG, outside->event);
    memcpy(outside->table, "B02", 4);
    outside->created_ms = (int64_t)(DJ_NOW + 5) * 1000;
    outside->updated_ms = outside->created_ms;
    change = dj_request_book(BOOK_EVENT_TAG, "B02", k_guest);
    CHECK(t, change != 0);
    CHECK_EQ_U64(t, dj_tick(PUSH_AT), 2);
    CHECK_EQ_U64(t, dj_change_state(change), RESV_CHANGE_FAILED);
    CHECK(t, core_str_eq(dj_change_reason(change), core_str_from_cstr("website: table taken")));
    CHECK_EQ_U64(t, dj_site.writes, 0);
    CHECK_EQ_U64(t, dj_site.errors, 1);
    CHECK_EQ_U64(t, dj_tick(PULL_AT), 1);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES + 3);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK(t, dj_quiet());
}

static void lose_the_next(dj_sql_t sql) {
    dj_site.fault = DJ_FAULT_LOST;
    dj_site.fault_sql = (uint8_t)sql;
    dj_site.fault_times = 1;
}

static void t_a_lost_answer_to_an_update_is_not_written_twice(ctest_t *t) {
    uint32_t change;
    CHECK(t, cold_start());
    change = dj_request_update(LOST_TAG, RESV_F_PARTY, LOST_PARTY, NULL, NULL);
    lose_the_next(DJ_SQL_UPDATE);
    CHECK_EQ_U64(t, dj_tick(PUSH_AT), 2);
    CHECK_EQ_U64(t, dj_stats.last_outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, dj_change_state(change), RESV_CHANGE_WAITING);
    CHECK_EQ_U64(t, dj_ticks(PUSH_AT + 1, PUSH_AT + 60, 5), 0);
    CHECK_EQ_U64(t, dj_tick(PUSH_AT + 60), 2);
    CHECK_EQ_U64(t, dj_change_state(change), RESV_CHANGE_APPLIED);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_UPDATE], 1);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_CHECK], 2);
    CHECK_EQ_U64(t, dj_site.writes, 1);
    CHECK_EQ_I64(t, dj_row_of(LOST_TAG)->party, LOST_PARTY);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES + 4);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK(t, dj_quiet());
}

static void t_a_lost_answer_to_a_booking_is_not_inserted_twice(ctest_t *t) {
    uint32_t change;
    CHECK(t, cold_start());
    change = dj_request_book(BOOK_EVENT_TAG, "B03", k_guest);
    lose_the_next(DJ_SQL_BOOK);
    CHECK_EQ_U64(t, dj_tick(PUSH_AT), 2);
    CHECK_EQ_U64(t, dj_change_state(change), RESV_CHANGE_WAITING);
    CHECK_EQ_U64(t, dj_live_rows(), DJ_RESERVATIONS + 1);
    CHECK_EQ_U64(t, dj_tick(PUSH_AT + 60), 2);
    CHECK_EQ_U64(t, dj_change_state(change), RESV_CHANGE_APPLIED);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_BOOK], 1);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_CHECK], 2);
    CHECK_EQ_U64(t, dj_live_rows(), DJ_RESERVATIONS + 1);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES + 4);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK(t, dj_quiet());
}

CTEST_SUITE("d1joint_push", {"an_update_is_written_and_confirmed", t_an_update_is_written_and_confirmed},
            {"a_cancel_is_written_and_confirmed", t_a_cancel_is_written_and_confirmed},
            {"a_reinstate_is_written_and_confirmed", t_a_reinstate_is_written_and_confirmed},
            {"a_booking_is_inserted_and_confirmed", t_a_booking_is_inserted_and_confirmed},
            {"a_refused_booking_ends_failed_with_the_website_reason",
             t_a_refused_booking_ends_failed_with_the_website_reason},
            {"a_lost_answer_to_an_update_is_not_written_twice", t_a_lost_answer_to_an_update_is_not_written_twice},
            {"a_lost_answer_to_a_booking_is_not_inserted_twice", t_a_lost_answer_to_a_booking_is_not_inserted_twice})
