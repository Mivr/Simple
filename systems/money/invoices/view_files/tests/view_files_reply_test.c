#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_files/tests/view_files_bench.h"

static const char unavailable[] = "the invoice list is not available.\n";

static bool opened(void) {
    vfb_reading reading;
    if (!vfb_reset() || !vfb_seed_people()) return false;
    vfb_set_now(vfb_local("2026-12-01", 10, 0));
    if (vfb_filler(1) != 1u) return false;
    reading = vfb_reading_of(1, "204123454", "2026-11-20", 4530);
    return vfb_read(&reading);
}

static bool broken(const invoices_answered_files *answered, const vfb_tail *tail) {
    const vfb_reply reply = {.is_error = true, .text = unavailable};
    return vfb_reply_is(answered, tail, &reply);
}

static void t_bad_arguments_are_the_text_and_a_line_end(ctest_t *test) {
    const vfb_reply reply = {.is_error = true, .text = "offset: give a whole number from 0 to 8192.\n"};
    const vfb_tail tail = {.text = "offset: give a whole number from 0 to 8192."};
    CHECK(test, opened());
    for (uint16_t tool = VIEW_FILES_TOOL_SUBMIT_FILE; tool <= VIEW_FILES_TOOL_SUBMIT_READING; tool++) {
        invoices_answered_files answered = vfb_answered(tool, INVOICES_OUTCOME_BAD_ARGUMENTS);
        CHECK(test, vfb_reply_is(&answered, &tail, &reply));
    }
}

static void t_a_broken_answer_is_the_unavailable_text(ctest_t *test) {
    const vfb_tail tail = {.text = "ignored"};
    CHECK(test, opened());
    for (uint16_t tool = VIEW_FILES_TOOL_SUBMIT_FILE; tool <= VIEW_FILES_TOOL_SUBMIT_READING; tool++) {
        invoices_answered_files answered = vfb_answered(tool, INVOICES_OUTCOME_BROKEN);
        CHECK(test, broken(&answered, &tail));
    }
}

static void t_bad_arguments_without_a_text_or_with_paths_are_broken(ctest_t *test) {
    invoices_answered_files empty = vfb_answered(VIEW_FILES_TOOL_LIST_FILES, INVOICES_OUTCOME_BAD_ARGUMENTS);
    invoices_answered_files with_path = vfb_answered(VIEW_FILES_TOOL_LIST_FILES, INVOICES_OUTCOME_BAD_ARGUMENTS);
    const vfb_tail none = {0};
    const vfb_tail path = {.text = "offset: wrong.", .path = "p"};
    CHECK(test, opened());
    CHECK(test, broken(&empty, &none) && broken(&with_path, &path));
}

static void t_a_files_answer_for_another_tool_gets_the_broken_text(ctest_t *test) {
    const vfb_tail none = {0};
    CHECK(test, opened());
    for (uint16_t tool = VIEW_FILES_TOOL_SUBMIT_READING + 1u; tool <= CALL_TOOL_MAX && tool < 14u; tool++) {
        invoices_answered_files answered = vfb_waiting(false, 0);
        answered.call.ticket.tool = tool;
        CHECK(test, broken(&answered, &none));
        CHECK_EQ_U64(test, evtest_output_count(&vfb_kit()->bench), 1);
    }
}

static void t_outcomes_a_tool_cannot_have_are_broken(ctest_t *test) {
    invoices_answered_files list_done = vfb_done(VIEW_FILES_TOOL_LIST_FILES, 0, INVOICES_RESULT_DONE);
    invoices_answered_files file_read = vfb_answered(VIEW_FILES_TOOL_SUBMIT_FILE, INVOICES_OUTCOME_READ);
    invoices_answered_files reading_read = vfb_answered(VIEW_FILES_TOOL_SUBMIT_READING, INVOICES_OUTCOME_READ);
    invoices_answered_files zero = vfb_answered(VIEW_FILES_TOOL_LIST_FILES, 0);
    invoices_answered_files past = vfb_answered(VIEW_FILES_TOOL_LIST_FILES, INVOICES_OUTCOME_BROKEN + 1u);
    const vfb_tail none = {0};
    CHECK(test, opened());
    file_read.invoice = 1;
    reading_read.invoice = 1;
    CHECK(test, broken(&list_done, &none) && broken(&file_read, &none) && broken(&reading_read, &none));
    CHECK(test, broken(&zero, &none) && broken(&past, &none));
}

static void t_a_waiting_list_has_nothing_else_set(ctest_t *test) {
    invoices_answered_files invoice = vfb_waiting(false, 0);
    invoices_answered_files result = vfb_waiting(false, 0);
    invoices_answered_files state = vfb_waiting(false, 0);
    invoices_answered_files flags = vfb_waiting(false, 0);
    invoices_answered_files include = vfb_waiting(false, 0);
    const vfb_tail none = {0};
    CHECK(test, opened());
    invoice.invoice = 1;
    result.result = INVOICES_RESULT_DONE;
    state.reading_state = INVOICES_READ;
    flags.flags = INVOICES_FILES_TOPPED_UP;
    include.include_unreadable = 2;
    CHECK(test, broken(&invoice, &none) && broken(&result, &none) && broken(&state, &none));
    CHECK(test, broken(&flags, &none) && broken(&include, &none));
}

static void t_a_file_needs_its_invoice_its_texts_and_its_result(ctest_t *test) {
    invoices_answered_files unknown = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 2, INVOICES_RESULT_DONE);
    invoices_answered_files no_result = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_NONE);
    invoices_answered_files flagged = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_DONE);
    invoices_answered_files wide = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_UNCHANGED);
    invoices_answered_files state = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_DONE);
    const vfb_tail both = {.path = "p", .drive_id = "d"};
    const vfb_tail path = {.path = "p"};
    CHECK(test, opened());
    flagged.flags = INVOICES_FILES_TOPPED_UP;
    wide.flags = INVOICES_FILES_IBANS_FULL;
    state.reading_state = INVOICES_READ;
    CHECK(test, broken(&unknown, &both) && broken(&no_result, &both) && broken(&flagged, &both));
    CHECK(test, broken(&wide, &both) && broken(&state, &both) && broken(&unknown, &path));
    CHECK(test, broken(&no_result, &path));
}

static void t_a_file_needs_both_its_path_and_its_drive_file_id(ctest_t *test) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_DONE);
    const vfb_tail path_only = {.path = "p"};
    const vfb_tail drive_only = {.drive_id = "d"};
    const vfb_tail both = {.path = "p", .drive_id = "d"};
    CHECK(test, opened());
    CHECK(test, broken(&answered, &path_only) && broken(&answered, &drive_only));
    CHECK(test, vfb_ok_with(&answered, &both)[0] == 'A');
}

static void t_a_reading_needs_its_invoice_state_and_flags(ctest_t *test) {
    invoices_answered_files unknown = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 2, INVOICES_RESULT_DONE);
    invoices_answered_files no_state = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_RESULT_DONE);
    invoices_answered_files high_state = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_RESULT_DONE);
    invoices_answered_files topped = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_RESULT_DONE);
    invoices_answered_files paths = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_RESULT_DONE);
    const vfb_tail none = {0};
    const vfb_tail path = {.path = "p"};
    CHECK(test, opened());
    no_state.reading_state = 0;
    high_state.reading_state = INVOICES_SKIPPED + 1u;
    topped.flags = INVOICES_FILES_TOPPED_UP;
    CHECK(test, broken(&unknown, &none) && broken(&no_state, &none) && broken(&high_state, &none));
    CHECK(test, broken(&topped, &none) && broken(&paths, &path));
}

static void t_a_refusal_needs_a_reason_and_what_its_text_reads(ctest_t *test) {
    invoices_answered_files zero = vfb_refused(VIEW_FILES_TOOL_SUBMIT_FILE, 0, 0);
    invoices_answered_files past = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_REJECT_MAX + 1u);
    invoices_answered_files decided = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 2, INVOICES_REJECT_PERSON_DECIDED);
    invoices_answered_files read = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 2, INVOICES_REJECT_ALREADY_READ);
    invoices_answered_files plain = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 2, INVOICES_REJECT_UNKNOWN);
    const vfb_tail none = {0};
    CHECK(test, opened());
    CHECK(test, broken(&zero, &none) && broken(&past, &none) && broken(&decided, &none) && broken(&read, &none));
    CHECK_EQ_STR(test, vfb_error(&plain), "Refused: the reading is not valid (reason 4); nothing changed.\n");
}

static void t_a_tail_that_does_not_fit_is_broken(ctest_t *test) {
    invoices_answered_files waiting = vfb_waiting(false, 0);
    invoices_answered_files file = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_DONE);
    unsigned char tail[4] = {'a', 'b', 'c', 'd'};
    CHECK(test, opened());
    waiting.text_bytes = 3;
    CHECK(test, vfb_deliver_bytes(&waiting, tail, 3) == EVTEST_OK);
    CHECK(test, vfb_is_error() && vfb_has("not available"));
    file.path_len = 2;
    file.drive_id_len = 2;
    CHECK(test, vfb_deliver_bytes(&file, tail, 4) == EVTEST_OK && !vfb_is_error() && vfb_has("Added invoice 1"));
}

static void t_a_tail_unlike_its_parts_is_broken_when_it_reaches_the_view(ctest_t *test) {
    invoices_answered_files bad = vfb_answered(VIEW_FILES_TOOL_LIST_FILES, INVOICES_OUTCOME_BAD_ARGUMENTS);
    static vfb_direct_run run;
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    bad.text_bytes = 3;
    vfb_direct(&bad, "abcd", 4, &run);
    CHECK(test, vfb_direct_text(&run, &shown, &is_error) && is_error && shown.len == strlen(unavailable));
    bad.text_bytes = 5;
    vfb_direct(&bad, "abcd", 4, &run);
    CHECK(test, vfb_direct_text(&run, &shown, &is_error) && is_error && shown.len == strlen(unavailable));
}

static void t_a_file_tail_unlike_its_parts_is_broken_at_the_view(ctest_t *test) {
    invoices_answered_files file = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_DONE);
    static vfb_direct_run run;
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    file.path_len = 2;
    file.drive_id_len = 2;
    vfb_direct(&file, "abc", 3, &run);
    CHECK(test, vfb_direct_text(&run, &shown, &is_error) && is_error && shown.len == strlen(unavailable));
}

static void t_the_reply_echoes_the_connection_once(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    const vfb_tail none = {0};
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    CHECK(test, opened() && vfb_deliver(&answered, &none) == EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&vfb_kit()->bench), 1);
    CHECK(test, evtest_output(&vfb_kit()->bench, 0, &head, &payload));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, head.kind, INVOICES_CALL_REPLY);
    CHECK_EQ_U64(test, fixed.conn, 0x1122334455667788u);
    CHECK_EQ_U64(test, fixed.is_error, 0);
}

static void t_an_argument_text_keeps_every_byte_value(ctest_t *test) {
    unsigned char tail[257];
    invoices_answered_files answered = vfb_answered(VIEW_FILES_TOOL_SUBMIT_READING, INVOICES_OUTCOME_BAD_ARGUMENTS);
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    for (size_t value = 0; value < 256u; value++) tail[value] = (unsigned char)value;
    answered.text_bytes = 256;
    CHECK(test, vfb_deliver_bytes(&answered, tail, 256) == EVTEST_OK && vfb_rendered(&shown, &is_error));
    CHECK(test, is_error && shown.len == 257u && memcmp(shown.ptr, tail, 256) == 0 && shown.ptr[256] == '\n');
}

static const char *every_byte_text(unsigned char first, unsigned char last) {
    static char bytes[256];
    size_t length = 0;
    for (unsigned value = first; value <= last; value++) bytes[length++] = (char)value;
    bytes[length] = 0;
    return bytes;
}

static void t_user_texts_are_written_as_invtool_wrote_them(ctest_t *test) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_RESULT_UNCHANGED);
    const char *note = every_byte_text(1, 160);
    CHECK(test, opened());
    CHECK(test, vfb_text_set(1, INVOICES_FIELD_READER_NOTE, note));
    CHECK(test, vfb_text_set(1, INVOICES_FIELD_PATH, every_byte_text(1, 255)));
    vfb_record(1)->reader_state = INVOICES_UNREADABLE;
    answered.reading_state = INVOICES_UNREADABLE;
    CHECK(test, vfb_ok(&answered)[0] == 'A');
    CHECK(test, strstr(vfb_text(), note) != NULL);
    CHECK(test, strstr(vfb_text(), every_byte_text(1, 255)) != NULL);
}

static bool broken_reply(invoices_answered_files *answered, vfb_direct_run *run) {
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    vfb_direct(answered, "", 0, run);
    return vfb_direct_text(run, &shown, &is_error) && is_error && shown.len == strlen(unavailable);
}

static void t_a_missing_selector_is_broken(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    static vfb_direct_run run;
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    run.reads_missing = 0;
    vfb_direct(&answered, "", 0, &run);
    CHECK(test, vfb_direct_text(&run, &shown, &is_error) && !is_error);
    for (uint32_t missing = 1; missing <= 4u; missing++) {
        run.reads_missing = missing;
        CHECK(test, broken_reply(&answered, &run));
    }
}

static void t_an_unknown_time_never_counts_overdue_days(ctest_t *test) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_RESULT_UNCHANGED);
    CHECK(test, opened());
    vfb_set_time_us(INT64_MIN);
    CHECK(test, vfb_ok(&answered)[0] == 'A');
    CHECK(test, vfb_has("| due 2026-12-04 (none printed) | "));
}

CTEST_SUITE("view_files_reply",
            {"bad_arguments_are_the_text_and_a_line_end", t_bad_arguments_are_the_text_and_a_line_end},
            {"a_broken_answer_is_the_unavailable_text", t_a_broken_answer_is_the_unavailable_text},
            {"bad_arguments_without_a_text_or_with_paths_are_broken", t_bad_arguments_without_a_text_or_with_paths_are_broken},
            {"a_files_answer_for_another_tool_gets_the_broken_text", t_a_files_answer_for_another_tool_gets_the_broken_text},
            {"outcomes_a_tool_cannot_have_are_broken", t_outcomes_a_tool_cannot_have_are_broken},
            {"a_waiting_list_has_nothing_else_set", t_a_waiting_list_has_nothing_else_set},
            {"a_file_needs_its_invoice_its_texts_and_its_result", t_a_file_needs_its_invoice_its_texts_and_its_result},
            {"a_file_needs_both_its_path_and_its_drive_file_id", t_a_file_needs_both_its_path_and_its_drive_file_id},
            {"a_reading_needs_its_invoice_state_and_flags", t_a_reading_needs_its_invoice_state_and_flags},
            {"a_refusal_needs_a_reason_and_what_its_text_reads", t_a_refusal_needs_a_reason_and_what_its_text_reads},
            {"a_tail_that_does_not_fit_is_broken", t_a_tail_that_does_not_fit_is_broken},
            {"a_tail_unlike_its_parts_is_broken_when_it_reaches_the_view",
             t_a_tail_unlike_its_parts_is_broken_when_it_reaches_the_view},
            {"a_file_tail_unlike_its_parts_is_broken_at_the_view", t_a_file_tail_unlike_its_parts_is_broken_at_the_view},
            {"the_reply_echoes_the_connection_once", t_the_reply_echoes_the_connection_once},
            {"an_argument_text_keeps_every_byte_value", t_an_argument_text_keeps_every_byte_value},
            {"user_texts_are_written_as_invtool_wrote_them", t_user_texts_are_written_as_invtool_wrote_them},
            {"a_missing_selector_is_broken", t_a_missing_selector_is_broken},
            {"an_unknown_time_never_counts_overdue_days", t_an_unknown_time_never_counts_overdue_days})
