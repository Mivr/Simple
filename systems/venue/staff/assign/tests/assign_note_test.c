#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"
#include "systems/venue/staff/assign/tests/assign_direct.h"

static evtest_rc assign_with(unsigned event, const bench_put *put, const char *note) {
    static staff_put_shift request;
    request = assign_bench_shift(event, put);
    return bench_send_shift(STAFF_SHIFTS_ASSIGN, &request, note);
}

static bool text_is(unsigned event, uint8_t position, uint8_t slot, const char *text) {
    core_str_t held = bench_note_text(event, position, slot);
    return held.len == strlen(text) && memcmp(held.ptr, text, held.len) == 0;
}

static void t_assign_with_a_note_sets_it_after_the_row(ctest_t *test) {
    bench_put put = {BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0};
    staff_note note;
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_with(1, &put, "brings the guest list"), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 3);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_ROW_SET);
    CHECK_EQ_U64(test, assign_bench_kind(1), STAFF_SHIFTS_NOTE_SET);
    note = bench_note_at(1);
    CHECK_EQ_U64(test, note.note_bytes, 21);
    CHECK_EQ_U64(test, note.position, BENCH_HOST);
    CHECK_EQ_U64(test, bench_answer_outcome(2), STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_answer_note_outcome(2), STAFF_NOTE_SET);
    CHECK(test, text_is(1, BENCH_HOST, 1, "brings the guest list"));
    CHECK_EQ_U64(test, assign_bench_roster()->n_notes, 1);
}

static void t_the_same_note_again_changes_nothing_and_a_new_one_replaces_it(ctest_t *test) {
    bench_put put = {BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0};
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_with(1, &put, "brings the guest list"), EVTEST_OK);
    CHECK_EQ_I64(test, assign_with(1, &put, "brings the guest list"), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 1);
    CHECK_EQ_U64(test, bench_answer_outcome(0), STAFF_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, bench_answer_note_outcome(0), STAFF_NOTE_UNCHANGED);
    CHECK_EQ_I64(test, assign_with(1, &put, "brings the list"), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 2);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_NOTE_SET);
    CHECK_EQ_U64(test, bench_answer_outcome(1), STAFF_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, bench_answer_note_outcome(1), STAFF_NOTE_SET);
    CHECK(test, text_is(1, BENCH_HOST, 1, "brings the list"));
}

static void t_an_empty_note_clears_and_clears_nothing_twice(ctest_t *test) {
    bench_put put = {BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0};
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_with(1, &put, "brings the list"), EVTEST_OK);
    CHECK_EQ_I64(test, assign_with(1, &put, ""), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 2);
    CHECK_EQ_U64(test, bench_note_at(0).note_bytes, 0);
    CHECK_EQ_U64(test, bench_answer_note_outcome(1), STAFF_NOTE_CLEARED);
    CHECK_EQ_U64(test, bench_note_text(1, BENCH_HOST, 1).len, 0);
    CHECK_EQ_I64(test, assign_with(1, &put, ""), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 1);
    CHECK_EQ_U64(test, bench_answer_note_outcome(0), STAFF_NOTE_UNCHANGED);
    CHECK_EQ_I64(test, assign_with(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 0}, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_note_outcome(1), STAFF_NOTE_UNCHANGED);
}

static void t_a_refused_note_leaves_the_assignment_done(ctest_t *test) {
    bench_put put = {BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0};
    staff_shift_refusal refusal;
    staff_answered_shifts answered;
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_with(1, &put, "tab\there"), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 3);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_ROW_SET);
    refusal = assign_bench_refusal(1);
    CHECK_EQ_U64(test, refusal.command, STAFF_SHIFT_COMMAND_PUT_NOTE);
    CHECK_EQ_U64(test, refusal.reason, STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refusal.position, BENCH_HOST);
    CHECK_EQ_U64(test, refusal.slot, 1);
    answered = assign_bench_answered(2);
    CHECK_EQ_U64(test, answered.outcome, STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, answered.reason, 0);
    CHECK_EQ_U64(test, answered.note_outcome, STAFF_NOTE_REFUSED);
    CHECK_EQ_U64(test, answered.note_reason, STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_HOST, 1), BENCH_KIM);
    CHECK_EQ_U64(test, assign_bench_roster()->n_notes, 0);
    CHECK_EQ_U64(test, assign_bench_roster()->n_rejected, 1);
}

static void t_a_note_follows_the_text_rules(ctest_t *test) {
    bench_put put = {BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0};
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_with(1, &put, "\x01"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_note_reason(2), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_I64(test, assign_with(1, &put, "\xff"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_note_reason(1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_I64(test, assign_with(1, &put, "a\x7f"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_note_reason(1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_I64(test, assign_with(1, &put, "\xc3\xa9t\xc3\xa9 shift"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_note_outcome(assign_bench_count() - 1u), STAFF_NOTE_SET);
}

static void t_a_full_52_byte_note_is_kept_whole(ctest_t *test) {
    const char *text = "0123456789012345678901234567890123456789012345678901";
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_with(1, &(bench_put){BENCH_BARMAN, 1, BENCH_ALEX, 0, 0, 0, 0}, text), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_note_outcome(2), STAFF_NOTE_SET);
    CHECK(test, text_is(1, BENCH_BARMAN, 1, text));
}

static void t_add_with_a_note_puts_it_on_the_new_slot(ctest_t *test) {
    staff_put_shift request;
    CHECK(test, assign_bench_scene());
    request = assign_bench_shift(1, &(bench_put){.position = BENCH_BARMAN, .person = BENCH_SAM});
    CHECK_EQ_I64(test, bench_send_shift(STAFF_SHIFTS_ADD, &request, "spare apron"), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 3);
    CHECK_EQ_U64(test, bench_row_at(0).slot, 3);
    CHECK_EQ_U64(test, bench_note_at(1).slot, 3);
    CHECK_EQ_U64(test, bench_answer_slot(2), 3);
    CHECK_EQ_U64(test, bench_answer_note_outcome(2), STAFF_NOTE_SET);
    CHECK(test, text_is(1, BENCH_BARMAN, 3, "spare apron"));
}

static void t_a_refused_request_does_not_touch_the_note(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_with(1, &(bench_put){BENCH_HOST, 1, BENCH_SAM, 0, 0, 0, 0}, "kept"), EVTEST_OK);
    CHECK_EQ_I64(test, assign_with(1, &(bench_put){BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0}, "other"), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 2);
    CHECK_EQ_U64(test, bench_answer_reason(1), STAFF_SHIFT_REASON_TAKEN);
    CHECK_EQ_U64(test, bench_answer_note_outcome(1), STAFF_NOTE_NONE);
    CHECK(test, text_is(1, BENCH_HOST, 1, "kept"));
}

static void t_a_note_that_does_not_fit_its_tail_is_malformed(ctest_t *test) {
    static direct_sink sink;
    staff_put_shift request = assign_bench_shift(1, &(bench_put){BENCH_HOST, 1, BENCH_KIM, 0, 0, 0, 0});
    direct_call call = {.kind = STAFF_SHIFTS_ASSIGN, .payload = &request, .payload_bytes = sizeof request,
                        .tail = (const unsigned char *)"abcdef", .tail_bytes = 3,
                        .world = {assign_bench_roster(), bench_reader().calendar, bench_people()}};
    CHECK(test, assign_bench_scene());
    request.note_given = 1;
    request.note_bytes = 5;
    direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, sink.kinds[0], STAFF_SHIFTS_REJECTED);
    request.note_bytes = 3;
    request.note_given = 0;
    direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], STAFF_SHIFTS_REJECTED);
    request.note_given = 1;
    request.note_bytes = STAFF_NOTE_MAX + 1;
    call.tail_bytes = STAFF_NOTE_MAX + 1;
    call.tail = (const unsigned char *)"0123456789012345678901234567890123456789012345678901234";
    direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], STAFF_SHIFTS_REJECTED);
}

static void fill_notes(unsigned count) {
    char text[16];
    for (unsigned index = 0; index < count; index++) {
        (void)snprintf(text, sizeof text, "note %u", index);
        (void)assign_bench_note(BENCH_FAR_EVENT + index / 16, BENCH_HOST, (uint8_t)(1 + index % 16), text);
    }
}

static void t_the_512th_note_fits_and_the_513th_is_refused(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    fill_notes(SHIFTS_NOTES_CAP - 1);
    CHECK_EQ_U64(test, assign_bench_roster()->n_notes, SHIFTS_NOTES_CAP - 1);
    CHECK_EQ_I64(test, assign_with(1, &(bench_put){BENCH_HOST, 1, BENCH_ALEX, 0, 0, 0, 0}, "the 512th"), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_roster()->n_notes, SHIFTS_NOTES_CAP);
    CHECK_EQ_I64(test, assign_with(1, &(bench_put){BENCH_BARMAN, 1, BENCH_SAM, 0, 0, 0, 0}, "the 513th"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_outcome(2), STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_answer_note_outcome(2), STAFF_NOTE_REFUSED);
    CHECK_EQ_U64(test, bench_answer_note_reason(2), STAFF_SHIFT_REASON_FULL_NOTES);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 1), BENCH_SAM);
    CHECK_EQ_I64(test, assign_with(1, &(bench_put){BENCH_HOST, 1, BENCH_ALEX, 0, 0, 0, 0}, "changed while full"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_answer_note_outcome(1), STAFF_NOTE_SET);
    CHECK(test, text_is(1, BENCH_HOST, 1, "changed while full"));
}

CTEST_SUITE("assign_note",
    {"assign_with_a_note_sets_it_after_the_row", t_assign_with_a_note_sets_it_after_the_row},
    {"the_same_note_again_changes_nothing_and_a_new_one_replaces_it",
     t_the_same_note_again_changes_nothing_and_a_new_one_replaces_it},
    {"an_empty_note_clears_and_clears_nothing_twice", t_an_empty_note_clears_and_clears_nothing_twice},
    {"a_refused_note_leaves_the_assignment_done", t_a_refused_note_leaves_the_assignment_done},
    {"a_note_follows_the_text_rules", t_a_note_follows_the_text_rules},
    {"a_full_52_byte_note_is_kept_whole", t_a_full_52_byte_note_is_kept_whole},
    {"add_with_a_note_puts_it_on_the_new_slot", t_add_with_a_note_puts_it_on_the_new_slot},
    {"a_refused_request_does_not_touch_the_note", t_a_refused_request_does_not_touch_the_note},
    {"a_note_that_does_not_fit_its_tail_is_malformed", t_a_note_that_does_not_fit_its_tail_is_malformed},
    {"the_512th_note_fits_and_the_513th_is_refused", t_the_512th_note_fits_and_the_513th_is_refused})
