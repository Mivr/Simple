#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

static bool seeded(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 1, view_bench_local("2026-12-05", 12, 0), "T");
    return view_bench_open() && view_bench_raise_one(&raise) == 1;
}

static const char *first_line(void) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_ALL, 0, NOTIFY_VIEW_NO_UPPER_DAY, 0);
    return view_bench_line(view_bench_ok(&list), 1);
}

static void t_stored_times_nights_and_amounts_print_as_dates_and_money(ctest_t *test) {
    alerts_record *record;
    CHECK(test, seeded());
    record = &view_bench_list_mut()->records[0];
    record->raised_utc = INT64_MAX;
    record->night = INT32_MAX;
    record->amount_cents = INT64_MIN;
    record->state = ALERTS_STATE_DONE;
    record->done_utc = INT64_MIN;
    record->done_by = UINT32_MAX;
    CHECK_EQ_STR(test, first_line(),
                 "1 | done | invoice unpaid | for invoice 1 | night 2199-12-31 | amount -92233720368547758.08 EUR | T | "
                 "raised 2199-12-31 02:00 | done by person 4294967295 1970-01-01 02:00");
    record->raised_utc = INT64_MIN;
    record->night = INT32_MIN;
    record->amount_cents = INT64_MAX;
    record->done_utc = INT64_MAX;
    CHECK_EQ_STR(test, first_line(),
                 "1 | done | invoice unpaid | for invoice 1 | night 1970-01-01 | amount 92233720368547758.07 EUR | T | "
                 "raised 1970-01-01 02:00 | done by person 4294967295 2199-12-31 02:00");
}

static void t_a_stored_title_length_past_the_field_shows_no_title(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_list_mut()->records[0].title_bytes = UINT8_MAX;
    CHECK_EQ_STR(test, first_line(),
                 "1 | open | invoice unpaid | for invoice 1 | night - | amount - |  | raised 2026-12-05 12:00");
}

static void t_a_stored_note_outside_the_pool_is_marked_incomplete(ctest_t *test) {
    alerts_record *record;
    CHECK(test, seeded());
    record = &view_bench_list_mut()->records[0];
    record->state = ALERTS_STATE_DONE;
    record->note_bytes = UINT16_MAX;
    record->note_at = UINT32_MAX;
    CHECK(test, strstr(first_line(), " | done by Ana Petrova") == NULL);
    CHECK(test, strstr(first_line(), " | done by person 0 1970-01-01 02:00 | note incomplete") != NULL);
    record->note_bytes = 2;
    record->note_at = ALERTS_NOTE_POOL - 1u;
    CHECK(test, strstr(first_line(), " | note incomplete") != NULL);
    record->note_at = ALERTS_NOTE_POOL - 2u;
    memcpy(view_bench_list_mut()->pool + ALERTS_NOTE_POOL - 2u, "ok", 2);
    CHECK(test, strstr(first_line(), " | note: ok") != NULL);
}

static void t_a_kind_with_no_words_is_shown_with_empty_words_and_hex(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_list_mut()->records[0].kind = 1;
    CHECK_EQ_STR(test, first_line(),
                 "1 | open |  | for subject 01000000000000000000000000000000 | night - | amount - | T | raised 2026-12-05 12:00");
}

static void t_a_state_that_is_neither_open_nor_done_is_shown_as_open(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_list_mut()->records[0].state = ALERTS_STATE_OPEN;
    CHECK(test, strstr(first_line(), "1 | open | invoice unpaid") != NULL);
    view_bench_list_mut()->records[0].state = ALERTS_STATE_OPEN | ALERTS_STATE_DONE;
    CHECK(test, strstr(first_line(), "1 | open | invoice unpaid") != NULL);
}

static void t_a_stored_count_past_the_cap_lists_only_what_exists(ctest_t *test) {
    notify_answered list = view_bench_open_list(0);
    const char *text;
    CHECK(test, seeded());
    view_bench_list_mut()->n_records = UINT32_MAX;
    text = view_bench_ok(&list);
    CHECK(test, strncmp(text, "1 open notification, newest first.\n1 | open | invoice unpaid", 60) == 0);
    CHECK(test, strstr(text, "Warning: the notification list is full (2048); new notifications are not recorded.\n") != NULL);
}

static void t_a_stored_open_count_is_shown_as_stored(ctest_t *test) {
    notify_answered changed = view_bench_marked(NOTIFY_OUTCOME_CHANGED, 1, 0);
    CHECK(test, seeded());
    view_bench_list_mut()->n_open = UINT32_MAX;
    CHECK(test, strstr(view_bench_ok(&changed), "\n4294967295 open notifications left.\n") != NULL);
}

static void t_a_stored_note_use_past_the_pool_leaves_no_room(ctest_t *test) {
    notify_answered refusal = view_bench_refusal(NOTIFY_REJECT_NOTES_FULL, 1);
    notify_answered list = view_bench_open_list(0);
    CHECK(test, seeded());
    view_bench_list_mut()->note_used = UINT32_MAX;
    CHECK(test, strstr(view_bench_error(&refusal), "for notes (0 bytes free);") != NULL);
    CHECK(test, strstr(view_bench_ok(&list), "Warning: room for 0 more bytes of notes.\n") != NULL);
}

static void t_a_stored_person_past_the_table_is_shown_by_number(ctest_t *test) {
    notify_answered again = view_bench_marked(NOTIFY_OUTCOME_UNCHANGED, 1, 0);
    CHECK(test, seeded());
    view_bench_list_mut()->records[0].state = ALERTS_STATE_DONE;
    view_bench_list_mut()->records[0].done_by = PEOPLE_CAP + 1u;
    view_bench_people_mut()->n_people = UINT32_MAX;
    CHECK(test, strstr(view_bench_ok(&again), "was already done by person 129 1970-01-01 02:00.\n") != NULL);
}

static void t_stored_filter_values_at_the_extremes_are_clamped(ctest_t *test) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_OPEN, INT32_MIN, INT32_MAX - 1, UINT16_MAX);
    CHECK(test, seeded());
    CHECK_EQ_STR(test, view_bench_ok(&list), "1 open notification raised 1970-01-01 to 2199-12-31, newest first.\n");
    list = view_bench_listing(NOTIFY_SHOW_OPEN, 1, INT32_MAX, 1);
    CHECK_EQ_STR(test, view_bench_ok(&list), "1 open notification raised from 1970-01-02, newest first.\n");
}

static void t_a_stored_reason_above_nine_is_shown_by_number(ctest_t *test) {
    notify_answered refusal = view_bench_refusal(UINT8_MAX, 1);
    CHECK(test, seeded());
    CHECK_EQ_STR(test, view_bench_error(&refusal), "Refused: the change is not valid (reason 255); nothing changed.\n");
}

static void t_a_night_one_past_the_last_shown_day_is_clamped(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_list_mut()->records[0].night = 84006;
    CHECK(test, strstr(first_line(), " | night 2199-12-31 | ") != NULL);
    view_bench_list_mut()->records[0].night = 84005;
    CHECK(test, strstr(first_line(), " | night 2199-12-31 | ") != NULL);
}

static void t_a_since_night_past_the_signed_range_is_not_shown(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_list_mut()->records[0].kind = NOTIFY_KIND_ADAPTER_FAILING;
    memset(view_bench_list_mut()->records[0].subject + 4, 0xFF, 4);
    CHECK(test, strstr(first_line(), " | for adapter 1 | ") != NULL);
    view_bench_list_mut()->records[0].subject[7] = 0x7F;
    CHECK(test, strstr(first_line(), " | for adapter 1, since night 2199-12-31 | ") != NULL);
}

CTEST_SUITE("notify_view_stored",
            {"stored_times_nights_and_amounts_print_as_dates_and_money",
             t_stored_times_nights_and_amounts_print_as_dates_and_money},
            {"a_stored_title_length_past_the_field_shows_no_title",
             t_a_stored_title_length_past_the_field_shows_no_title},
            {"a_stored_note_outside_the_pool_is_marked_incomplete",
             t_a_stored_note_outside_the_pool_is_marked_incomplete},
            {"a_kind_with_no_words_is_shown_with_empty_words_and_hex",
             t_a_kind_with_no_words_is_shown_with_empty_words_and_hex},
            {"a_state_that_is_neither_open_nor_done_is_shown_as_open",
             t_a_state_that_is_neither_open_nor_done_is_shown_as_open},
            {"a_stored_count_past_the_cap_lists_only_what_exists", t_a_stored_count_past_the_cap_lists_only_what_exists},
            {"a_stored_open_count_is_shown_as_stored", t_a_stored_open_count_is_shown_as_stored},
            {"a_stored_note_use_past_the_pool_leaves_no_room", t_a_stored_note_use_past_the_pool_leaves_no_room},
            {"a_stored_person_past_the_table_is_shown_by_number", t_a_stored_person_past_the_table_is_shown_by_number},
            {"stored_filter_values_at_the_extremes_are_clamped", t_stored_filter_values_at_the_extremes_are_clamped},
            {"a_stored_reason_above_nine_is_shown_by_number", t_a_stored_reason_above_nine_is_shown_by_number},
            {"a_night_one_past_the_last_shown_day_is_clamped", t_a_night_one_past_the_last_shown_day_is_clamped},
            {"a_since_night_past_the_signed_range_is_not_shown", t_a_since_night_past_the_signed_range_is_not_shown})
