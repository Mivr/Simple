#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { LAST_ROOM = ALERTS_NOTE_POOL % NOTIFY_NOTE_MAX, OTHER_PERSON = 9 };

static bool open_two(void) {
    return alerts_bench_open() && alerts_bench_record(NOTIFY_KIND_INVOICE_UNPAID, 1) == 1 &&
           alerts_bench_record(NOTIFY_KIND_INVOICE_UNPAID, 2) == 2;
}

static bool refused_as(const bench_mark *mark, uint8_t reason) {
    bench_answer answer = alerts_bench_answer(mark->notification <= NOTIFY_CAP ? mark->notification : 0u,
                                              NOTIFY_OUTCOME_REFUSED, reason);
    answer.person = mark->person;
    answer.note_given = mark->note != NULL && mark->note[0] != '\0';
    if (alerts_bench_count() != 2u || !alerts_bench_refused(0, mark->notification, reason)) return false;
    return alerts_bench_answered(1, &answer);
}

static bool sent_as(const bench_mark *mark, uint8_t reason) {
    return alerts_bench_mark(mark, false) == EVTEST_OK && refused_as(mark, reason);
}

static void t_a_valid_mark_done_emits_done_and_answers_changed(ctest_t *test) {
    bench_mark mark = {.notification = 2, .person = BENCH_PERSON};
    bench_answer answer = alerts_bench_answer(2, NOTIFY_OUTCOME_CHANGED, 0);
    CHECK(test, open_two());
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, false), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 2);
    CHECK(test, alerts_bench_done(0, &mark));
    CHECK(test, alerts_bench_answered(1, &answer));
}

static void t_the_fold_marks_the_record_done_by_the_person_at_the_head_time(ctest_t *test) {
    bench_mark mark = {.notification = 2, .person = BENCH_PERSON};
    const alerts_record *record;
    CHECK(test, open_two());
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    record = alerts_get(alerts_bench_list(), 2);
    CHECK_EQ_U64(test, record->state, ALERTS_STATE_DONE);
    CHECK_EQ_U64(test, record->done_by, BENCH_PERSON);
    CHECK_EQ_I64(test, record->done_utc, BENCH_NOW_S + 3600);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->state, ALERTS_STATE_OPEN);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 1);
}

static void t_bad_fields_are_refused_bad_field(ctest_t *test) {
    bench_mark mark = {.notification = 0, .person = BENCH_PERSON};
    CHECK(test, open_two());
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_BAD_FIELD));
    mark = (bench_mark){.notification = 1, .person = 0};
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_BAD_FIELD));
    mark = (bench_mark){.notification = NOTIFY_CAP + 1u, .person = BENCH_PERSON};
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_BAD_FIELD));
    mark = (bench_mark){.notification = UINT32_MAX, .person = BENCH_PERSON};
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 2);
}

static void t_a_note_over_160_bytes_never_reaches_the_handler(ctest_t *test) {
    char note[NOTIFY_NOTE_MAX + 2];
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON, .note = note};
    memset(note, 'n', sizeof note - 1u);
    note[sizeof note - 1u] = '\0';
    CHECK(test, open_two());
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, false), EVTEST_INVALID);
    note[NOTIFY_NOTE_MAX] = '\0';
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, false), EVTEST_OK);
    CHECK(test, alerts_bench_done(0, &mark));
}

static void t_an_id_above_the_count_is_refused_unknown(ctest_t *test) {
    bench_mark mark = {.notification = 3, .person = BENCH_PERSON};
    CHECK(test, open_two());
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_UNKNOWN));
}

static void t_the_first_failure_wins(ctest_t *test) {
    bench_mark mark = {.notification = 9, .person = 0, .note = "x"};
    CHECK(test, open_two());
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_BAD_FIELD));
    mark.person = BENCH_PERSON;
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_UNKNOWN));
}

static void t_marking_a_done_notification_again_answers_unchanged(ctest_t *test) {
    bench_mark first = {.notification = 1, .person = BENCH_PERSON};
    bench_mark again = {.notification = 1, .person = OTHER_PERSON, .note = "late"};
    bench_answer answer = alerts_bench_answer(1, NOTIFY_OUTCOME_UNCHANGED, 0);
    answer.person = OTHER_PERSON;
    answer.note_given = 1;
    CHECK(test, open_two());
    CHECK_EQ_I64(test, alerts_bench_mark(&first, true), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_mark(&again, false), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK(test, alerts_bench_answered(0, &answer));
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->done_by, BENCH_PERSON);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->note_bytes, 0);
}

static void t_a_note_is_stored_whole_with_the_done(ctest_t *test) {
    bench_mark mark = {.notification = 2, .person = BENCH_PERSON,
                       .note = "paid by transfer on 2026-12-04, after the bank holiday ends."};
    bench_answer answer = alerts_bench_answer(2, NOTIFY_OUTCOME_CHANGED, 0);
    core_str_t stored;
    answer.note_given = 1;
    CHECK(test, open_two());
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, false), EVTEST_OK);
    CHECK(test, alerts_bench_done(0, &mark));
    CHECK(test, alerts_bench_answered(1, &answer));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(alerts_bench_kit()), EVTEST_OK);
    stored = alerts_note(alerts_bench_list(), 2);
    CHECK_EQ_U64(test, stored.len, strlen(mark.note));
    CHECK_EQ_MEM(test, stored.ptr, stored.len, mark.note, strlen(mark.note));
}

static void t_a_note_of_exactly_the_room_left_is_accepted_and_one_more_refused(ctest_t *test) {
    char note[NOTIFY_NOTE_MAX + 1];
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON, .note = note};
    memset(note, 'n', sizeof note - 1u);
    note[LAST_ROOM + 1u] = '\0';
    CHECK(test, open_two());
    alerts_bench_preset_used(ALERTS_NOTE_POOL - LAST_ROOM);
    CHECK_EQ_U64(test, alerts_note_room(alerts_bench_list()), LAST_ROOM);
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_NOTES_FULL));
    note[LAST_ROOM] = '\0';
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_note_room(alerts_bench_list()), 0);
    mark = (bench_mark){.notification = 2, .person = BENCH_PERSON, .note = "x"};
    CHECK(test, sent_as(&mark, NOTIFY_REJECT_NOTES_FULL));
    mark.note = NULL;
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, false), EVTEST_OK);
    CHECK(test, alerts_bench_done(0, &mark));
}

static void t_a_done_record_is_unchanged_before_the_room_is_checked(ctest_t *test) {
    bench_mark first = {.notification = 1, .person = BENCH_PERSON};
    bench_mark again = {.notification = 1, .person = BENCH_PERSON, .note = "x"};
    CHECK(test, open_two());
    CHECK_EQ_I64(test, alerts_bench_mark(&first, true), EVTEST_OK);
    alerts_bench_preset_used(ALERTS_NOTE_POOL);
    CHECK_EQ_I64(test, alerts_bench_mark(&again, false), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK_EQ_U64(test, alerts_bench_kind(0), NOTIFY_ANSWERED);
}

static void t_a_160_byte_cyrillic_note_arrives_whole(ctest_t *test) {
    char note[NOTIFY_NOTE_MAX + 1];
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON, .note = note};
    for (uint32_t place = 0; place < NOTIFY_NOTE_MAX; place += 2u) memcpy(note + place, "Ж", 2);
    note[NOTIFY_NOTE_MAX] = '\0';
    CHECK(test, open_two());
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 1).len, NOTIFY_NOTE_MAX);
    CHECK_EQ_MEM(test, alerts_note(alerts_bench_list(), 1).ptr, NOTIFY_NOTE_MAX, note, NOTIFY_NOTE_MAX);
}

CTEST_SUITE("alerts_mark",
            {"a_valid_mark_done_emits_done_and_answers_changed", t_a_valid_mark_done_emits_done_and_answers_changed},
            {"the_fold_marks_the_record_done_by_the_person_at_the_head_time",
             t_the_fold_marks_the_record_done_by_the_person_at_the_head_time},
            {"bad_fields_are_refused_bad_field", t_bad_fields_are_refused_bad_field},
            {"a_note_over_160_bytes_never_reaches_the_handler", t_a_note_over_160_bytes_never_reaches_the_handler},
            {"an_id_above_the_count_is_refused_unknown", t_an_id_above_the_count_is_refused_unknown},
            {"the_first_failure_wins", t_the_first_failure_wins},
            {"marking_a_done_notification_again_answers_unchanged", t_marking_a_done_notification_again_answers_unchanged},
            {"a_note_is_stored_whole_with_the_done", t_a_note_is_stored_whole_with_the_done},
            {"a_note_of_exactly_the_room_left_is_accepted_and_one_more_refused",
             t_a_note_of_exactly_the_room_left_is_accepted_and_one_more_refused},
            {"a_done_record_is_unchanged_before_the_room_is_checked",
             t_a_done_record_is_unchanged_before_the_room_is_checked},
            {"a_160_byte_cyrillic_note_arrives_whole", t_a_160_byte_cyrillic_note_arrives_whole})
