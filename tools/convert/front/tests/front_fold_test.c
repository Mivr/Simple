#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/alerts.h"
#include "tools/convert/front/tests/front_build.h"
#include "tools/convert/front/tests/front_kit.h"

static const alerts_list *folded(ctest_t *test) {
    convert_report report;
    const alerts_list *list;
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_OK);
    list = convert_front_kit_state(CLUB_FRONT, "notify.list");
    CHECK(test, list != NULL);
    return list;
}

static void text_is(ctest_t *test, core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    CHECK_EQ_U64(test, text.len, length);
    if (text.len == length && length > 0) CHECK_EQ_MEM(test, text.ptr, length, expected, length);
}

static void t_opened_records_take_the_old_numbers_and_fields(ctest_t *test) {
    build_opened first = build_opened_of(BUILD_LABOUR_KIND, 1);
    build_opened second = build_opened_of(BUILD_MONEY_KIND, 2);
    const alerts_list *list;
    const alerts_record *record;
    CHECK(test, convert_front_kit_reset());
    second.amount = 12345;
    build_log_opened(0, &first);
    build_log_opened(0, &second);
    list = folded(test);
    if (list == NULL) return;
    CHECK_EQ_U64(test, list->n_records, 2);
    CHECK_EQ_U64(test, list->n_open, 2);
    record = alerts_get(list, 2);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->kind, BUILD_MONEY_KIND);
    CHECK_EQ_I64(test, record->amount_cents, 12345);
    CHECK_EQ_I64(test, record->night, second.night);
    CHECK_EQ_I64(test, record->raised_utc, second.raised);
    text_is(test, alerts_title(record), second.title);
    CHECK(test, alerts_raised(list, BUILD_LABOUR_KIND, alerts_get(list, 1)->subject));
}

static void t_done_marks_the_record_with_person_time_and_note(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    const alerts_list *list;
    const alerts_record *record;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    build_log_done(0, 1, 12, BUILD_NOW + 900);
    build_log_note(0, 1, "paid by hand");
    list = folded(test);
    if (list == NULL) return;
    record = alerts_get(list, 1);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, list->n_open, 0);
    CHECK_EQ_U64(test, record->state, ALERTS_STATE_DONE);
    CHECK_EQ_U64(test, record->done_by, BUILD_PERSON);
    CHECK_EQ_I64(test, record->done_utc, BUILD_NOW + 900);
    CHECK_EQ_U64(test, record->note_bytes, 12);
}

static void t_the_note_text_reads_back_whole(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    const alerts_list *list;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    build_log_done(0, 1, 12, BUILD_NOW + 900);
    build_log_note(0, 1, "paid by hand");
    list = folded(test);
    if (list == NULL) return;
    text_is(test, alerts_note(list, 1), "paid by hand");
    CHECK_EQ_U64(test, alerts_note_room(list), ALERTS_NOTE_POOL - 12);
}

static void t_a_repeated_pair_and_a_second_done_are_ignored_as_before(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    const alerts_list *list;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    build_log_opened(0, &spec);
    build_log_done(0, 1, 0, BUILD_NOW + 10);
    build_log_done(0, 1, 0, BUILD_NOW + 20);
    list = folded(test);
    if (list == NULL) return;
    CHECK_EQ_U64(test, list->n_records, 1);
    CHECK_EQ_U64(test, list->n_ignored, 2);
    CHECK_EQ_I64(test, alerts_get(list, 1)->done_utc, BUILD_NOW + 10);
}

static void t_refusals_are_counted_and_change_nothing_else(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    const alerts_list *list;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    build_log_rejected(0, 1, OLD_NOTIFY_MARK_DONE, NOTIFY_REJECT_NOTES_FULL);
    build_log_rejected(0, 1, OLD_NOTIFY_PUT_NOTE, NOTIFY_REJECT_NOT_DONE);
    list = folded(test);
    if (list == NULL) return;
    CHECK_EQ_U64(test, list->n_refused, 2);
    CHECK_EQ_U64(test, list->n_rejected, 0);
    CHECK_EQ_U64(test, list->n_open, 1);
    CHECK_EQ_U64(test, list->n_ignored, 0);
}

static void t_the_time_is_the_old_stamp_in_seconds(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    const alerts_list *list;
    CHECK(test, convert_front_kit_reset());
    spec.raised = 4102444800;
    build_log_opened(0, &spec);
    list = folded(test);
    if (list == NULL) return;
    CHECK_EQ_I64(test, alerts_get(list, 1)->raised_utc, 4102444800);
}

CTEST_SUITE("front_fold", {"opened_records_take_the_old_numbers_and_fields", t_opened_records_take_the_old_numbers_and_fields},
            {"done_marks_the_record_with_person_time_and_note", t_done_marks_the_record_with_person_time_and_note},
            {"the_note_text_reads_back_whole", t_the_note_text_reads_back_whole},
            {"a_repeated_pair_and_a_second_done_are_ignored_as_before", t_a_repeated_pair_and_a_second_done_are_ignored_as_before},
            {"refusals_are_counted_and_change_nothing_else", t_refusals_are_counted_and_change_nothing_else},
            {"the_time_is_the_old_stamp_in_seconds", t_the_time_is_the_old_stamp_in_seconds})
