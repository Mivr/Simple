#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

static const char unavailable[] = "the invoice list is not available.\n";

static bool opened(void) {
    vlb_reading reading;
    if (!vlb_reset() || !vlb_seed_people()) return false;
    vlb_set_now(vlb_local("2026-12-01", 10, 0));
    if (vlb_filler(1) != 1u) return false;
    reading = vlb_reading_of(1, "204123454", "2026-11-20", 4530);
    return vlb_read(&reading);
}

static bool broken(const invoices_answered_list *answered, const char *text) {
    const vlb_reply reply = {.is_error = true, .text = unavailable};
    return vlb_reply_is(answered, text, &reply);
}

static void t_bad_arguments_are_the_text_and_a_line_end(ctest_t *test) {
    const vlb_reply reply = {.is_error = true, .text = "status: give unpaid, paid, all or problems.\n"};
    CHECK(test, opened());
    for (uint16_t tool = VIEW_LIST_TOOL_LIST; tool <= VIEW_LIST_TOOL_MARK; tool++) {
        invoices_answered_list answered = vlb_answered(tool, INVOICES_OUTCOME_BAD_ARGUMENTS);
        CHECK(test, vlb_reply_is(&answered, "status: give unpaid, paid, all or problems.", &reply));
    }
}

static void t_a_broken_answer_is_the_unavailable_text(ctest_t *test) {
    CHECK(test, opened());
    for (uint16_t tool = VIEW_LIST_TOOL_LIST; tool <= VIEW_LIST_TOOL_MARK; tool++) {
        invoices_answered_list answered = vlb_answered(tool, INVOICES_OUTCOME_BROKEN);
        CHECK(test, broken(&answered, "ignored"));
    }
}

static void t_a_tool_outside_the_view_is_broken(ctest_t *test) {
    CHECK(test, opened());
    for (uint16_t tool = 0; tool < VIEW_LIST_TOOL_LIST; tool++) {
        invoices_answered_list answered = vlb_get_invoice(1);
        answered.call.ticket.tool = tool;
        CHECK(test, broken(&answered, ""));
    }
    for (uint16_t tool = INVOICES_TOOLS; tool <= CALL_TOOL_MAX && tool < INVOICES_TOOLS + 3u; tool++) {
        invoices_answered_list answered = vlb_get_invoice(1);
        answered.call.ticket.tool = tool;
        CHECK(test, broken(&answered, ""));
    }
}

static bool done_for_a_read_is_broken(void) {
    invoices_answered_list list_done = vlb_done(VIEW_LIST_TOOL_LIST, 1);
    invoices_answered_list get_done = vlb_done(VIEW_LIST_TOOL_GET, 1);
    list_done.status = INVOICES_LIST_UNPAID;
    return broken(&list_done, "") && broken(&get_done, "");
}

static bool read_for_a_change_or_no_outcome_is_broken(void) {
    invoices_answered_list correct_read = vlb_answered(VIEW_LIST_TOOL_CORRECT, INVOICES_OUTCOME_READ);
    invoices_answered_list zero = vlb_answered(VIEW_LIST_TOOL_GET, 0);
    correct_read.invoice = 1;
    zero.invoice = 1;
    return broken(&correct_read, "") && broken(&zero, "");
}

static bool outcome_past_the_last_is_broken(void) {
    invoices_answered_list past = vlb_answered(VIEW_LIST_TOOL_GET, INVOICES_OUTCOME_BROKEN + 1u);
    return broken(&past, "");
}

static void t_outcomes_a_tool_cannot_have_are_broken(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, done_for_a_read_is_broken() && read_for_a_change_or_no_outcome_is_broken());
    CHECK(test, outcome_past_the_last_is_broken());
}

static void t_a_list_needs_a_status_and_ordered_dates(ctest_t *test) {
    invoices_answered_list none = vlb_list(INVOICES_LIST_NONE, NULL, NULL, 0);
    invoices_answered_list high = vlb_list(INVOICES_LIST_PROBLEMS + 1u, NULL, NULL, 0);
    invoices_answered_list reversed = vlb_list(INVOICES_LIST_ALL, "2026-12-02", "2026-12-01", 0);
    invoices_answered_list equal = vlb_list(INVOICES_LIST_ALL, "2026-12-01", "2026-12-01", 0);
    CHECK(test, opened());
    CHECK(test, broken(&none, "") && broken(&high, "") && broken(&reversed, ""));
    CHECK_EQ_STR(test, vlb_ok(&equal), "No files from 2026-12-01 to 2026-12-01.\n");
}

static void t_a_get_needs_an_invoice_that_exists(ctest_t *test) {
    invoices_answered_list unknown = vlb_get_invoice(2);
    invoices_answered_list zero = vlb_get_invoice(0);
    invoices_answered_list stale = vlb_get_md5(2, 9);
    invoices_answered_list absent = vlb_get_md5(0, 9);
    CHECK(test, opened());
    CHECK(test, broken(&unknown, "") && broken(&zero, "") && broken(&stale, ""));
    CHECK_EQ_STR(test, vlb_ok(&absent), "No invoice has md5 00000000000000000000000000000009.\n");
}

static bool unknown_or_unchanged_change_is_broken(void) {
    invoices_answered_list unknown = vlb_done(VIEW_LIST_TOOL_MARK, 2);
    invoices_answered_list unlink_same = vlb_done(VIEW_LIST_TOOL_UNLINK, 1);
    invoices_answered_list mark_same = vlb_done(VIEW_LIST_TOOL_MARK, 1);
    unlink_same.result = INVOICES_RESULT_UNCHANGED;
    mark_same.result = INVOICES_RESULT_UNCHANGED;
    return broken(&unknown, "") && broken(&unlink_same, "") && broken(&mark_same, "");
}

static bool change_of_nothing_or_no_result_is_broken(void) {
    invoices_answered_list nothing = vlb_done(VIEW_LIST_TOOL_CORRECT, 1);
    invoices_answered_list no_result = vlb_done(VIEW_LIST_TOOL_LINK, 1);
    no_result.result = INVOICES_RESULT_NONE;
    return broken(&nothing, "") && broken(&no_result, "");
}

static void t_a_change_needs_its_invoice_and_its_result(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, unknown_or_unchanged_change_is_broken());
    CHECK(test, change_of_nothing_or_no_result_is_broken());
}

static bool refusal_without_a_known_reason_is_broken(void) {
    invoices_answered_list zero = vlb_refused(VIEW_LIST_TOOL_LINK, 1, 0);
    invoices_answered_list past = vlb_refused(VIEW_LIST_TOOL_LINK, 1, INVOICES_REJECT_MAX + 1u);
    return broken(&zero, "") && broken(&past, "");
}

static bool refusals_of_active_and_marked_are_broken(void) {
    invoices_answered_list active = vlb_refused(VIEW_LIST_TOOL_CORRECT, 2, INVOICES_REJECT_REQUEST_ACTIVE);
    invoices_answered_list marked = vlb_refused(VIEW_LIST_TOOL_MARK, 2, INVOICES_REJECT_ALREADY_MARKED);
    return broken(&active, "") && broken(&marked, "");
}

static void t_a_refusal_needs_a_reason_and_what_its_text_reads(ctest_t *test) {
    invoices_answered_list plain = vlb_refused(VIEW_LIST_TOOL_MARK, 2, INVOICES_REJECT_UNKNOWN);
    CHECK(test, opened());
    CHECK(test, refusal_without_a_known_reason_is_broken() && refusals_of_active_and_marked_are_broken());
    CHECK_EQ_STR(test, vlb_error(&plain), "Refused: the mark is not valid (reason 4); nothing changed.\n");
}

static void t_a_tail_that_does_not_fit_is_broken(ctest_t *test) {
    invoices_answered_list list = vlb_list(INVOICES_LIST_ALL, NULL, NULL, 0);
    invoices_answered_list get = vlb_get_invoice(1);
    invoices_answered_list bad = vlb_answered(VIEW_LIST_TOOL_LIST, INVOICES_OUTCOME_BAD_ARGUMENTS);
    invoices_answered_list empty = vlb_answered(VIEW_LIST_TOOL_LIST, INVOICES_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[4] = {'a', 'b', 'c', 'd'};
    CHECK(test, opened());
    list.text_bytes = 3;
    CHECK(test, vlb_deliver_bytes(&list, tail, 3) == EVTEST_OK);
    CHECK(test, vlb_is_error() && vlb_has("not available"));
    get.supplier_bytes = 2;
    CHECK(test, vlb_deliver_bytes(&get, tail, 2) == EVTEST_OK && vlb_has("not available"));
    bad.text_bytes = 2;
    bad.supplier_bytes = 2;
    CHECK(test, vlb_deliver_bytes(&bad, tail, 4) == EVTEST_OK && vlb_has("not available"));
    CHECK(test, broken(&empty, ""));
}

static void t_a_tail_unlike_its_parts_is_broken_when_it_reaches_the_view(ctest_t *test) {
    invoices_answered_list bad = vlb_answered(VIEW_LIST_TOOL_LIST, INVOICES_OUTCOME_BAD_ARGUMENTS);
    static vlb_direct_run run;
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    run.with_scratch = true;
    bad.text_bytes = 3;
    vlb_direct(&bad, "abcd", 4, &run);
    CHECK(test, vlb_direct_text(&run, &shown, &is_error) && is_error && shown.len == strlen(unavailable));
    bad.text_bytes = 5;
    vlb_direct(&bad, "abcd", 4, &run);
    CHECK(test, vlb_direct_text(&run, &shown, &is_error) && is_error && shown.len == strlen(unavailable));
}

static void t_the_reply_echoes_the_connection_once(ctest_t *test) {
    invoices_answered_list answered = vlb_get_invoice(1);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    CHECK(test, opened() && vlb_deliver(&answered, "", NULL) == EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&vlb_kit()->bench), 1);
    CHECK(test, evtest_output(&vlb_kit()->bench, 0, &head, &payload));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, head.kind, INVOICES_CALL_REPLY);
    CHECK_EQ_U64(test, fixed.conn, 0x1122334455667788u);
    CHECK_EQ_U64(test, fixed.is_error, 0);
}

static const char *every_byte_text(unsigned char first, unsigned char last) {
    static char bytes[256];
    size_t length = 0;
    for (unsigned value = first; value <= last; value++) bytes[length++] = (char)value;
    bytes[length] = 0;
    return bytes;
}

static void t_an_argument_text_keeps_every_byte_value(ctest_t *test) {
    unsigned char tail[257];
    invoices_answered_list answered = vlb_answered(VIEW_LIST_TOOL_LIST, INVOICES_OUTCOME_BAD_ARGUMENTS);
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    for (size_t value = 0; value < 256u; value++) tail[value] = (unsigned char)value;
    answered.text_bytes = 256;
    CHECK(test, vlb_deliver_bytes(&answered, tail, 256) == EVTEST_OK && vlb_rendered(&shown, &is_error));
    CHECK(test, is_error && shown.len == 257u && memcmp(shown.ptr, tail, 256) == 0 && shown.ptr[256] == '\n');
}

static bool reply_holds(invoices_answered_list *answered, const char *supplier, const char *needle) {
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    if (vlb_deliver(answered, "", supplier) != EVTEST_OK || !vlb_rendered(&shown, &is_error)) return false;
    return core_str_find(shown, core_str_from_cstr(needle)) != CORE_NPOS;
}

static void t_user_texts_are_written_as_invtool_wrote_them(ctest_t *test) {
    invoices_answered_list answered = vlb_get_invoice(1);
    CHECK(test, opened());
    CHECK(test, vlb_text_set(1, INVOICES_FIELD_READER_NOTE, every_byte_text(1, 160)));
    CHECK(test, reply_holds(&answered, NULL, every_byte_text(1, 160)));
    CHECK(test, vlb_text_set(1, INVOICES_FIELD_PATH, every_byte_text(1, 255)));
    CHECK(test, reply_holds(&answered, NULL, every_byte_text(1, 255)));
}

static void t_a_supplier_text_is_written_as_invtool_wrote_it(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_ALL, NULL, NULL, 0);
    CHECK(test, opened());
    CHECK(test, vlb_text_set(1, INVOICES_FIELD_SUPPLIER, every_byte_text(1, 120)));
    CHECK(test, reply_holds(&answered, every_byte_text(1, 120), every_byte_text(1, 120)));
}

static bool broken_reply(invoices_answered_list *answered, vlb_direct_run *run) {
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    vlb_direct(answered, "", 0, run);
    return vlb_direct_text(run, &shown, &is_error) && is_error && shown.len == strlen(unavailable);
}

static void t_a_missing_selector_or_scratch_is_broken(ctest_t *test) {
    invoices_answered_list answered = vlb_get_invoice(1);
    static vlb_direct_run run;
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    run.with_scratch = true;
    run.reads_missing = 0;
    vlb_direct(&answered, "", 0, &run);
    CHECK(test, vlb_direct_text(&run, &shown, &is_error) && !is_error);
    for (uint32_t missing = 1; missing <= 4u; missing++) {
        run.reads_missing = missing;
        CHECK(test, broken_reply(&answered, &run));
    }
    run.reads_missing = 0;
    run.with_scratch = false;
    CHECK(test, broken_reply(&answered, &run));
}

static void t_bad_arguments_with_a_supplier_part_are_broken(ctest_t *test) {
    invoices_answered_list answered = vlb_answered(VIEW_LIST_TOOL_LIST, INVOICES_OUTCOME_BAD_ARGUMENTS);
    static vlb_direct_run run;
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    CHECK(test, opened());
    answered.text_bytes = 2;
    answered.supplier_bytes = 1;
    run.with_scratch = true;
    vlb_direct(&answered, "abc", 3, &run);
    CHECK(test, vlb_direct_text(&run, &shown, &is_error) && is_error);
    CHECK_EQ_U64(test, shown.len, strlen(unavailable));
}

static void t_an_unknown_time_never_counts_overdue_days(ctest_t *test) {
    invoices_answered_list answered = vlb_get_invoice(1);
    CHECK(test, opened());
    vlb_set_time_us(INT64_MIN);
    vlb_ok(&answered);
    CHECK_EQ_STR(test, vlb_line(0), "Invoice 1: read; unpaid, due 2026-12-04 (none printed).");
}

CTEST_SUITE("view_list_reply",
            {"bad_arguments_are_the_text_and_a_line_end", t_bad_arguments_are_the_text_and_a_line_end},
            {"a_broken_answer_is_the_unavailable_text", t_a_broken_answer_is_the_unavailable_text},
            {"a_tool_outside_the_view_is_broken", t_a_tool_outside_the_view_is_broken},
            {"outcomes_a_tool_cannot_have_are_broken", t_outcomes_a_tool_cannot_have_are_broken},
            {"a_list_needs_a_status_and_ordered_dates", t_a_list_needs_a_status_and_ordered_dates},
            {"a_get_needs_an_invoice_that_exists", t_a_get_needs_an_invoice_that_exists},
            {"a_change_needs_its_invoice_and_its_result", t_a_change_needs_its_invoice_and_its_result},
            {"a_refusal_needs_a_reason_and_what_its_text_reads", t_a_refusal_needs_a_reason_and_what_its_text_reads},
            {"a_tail_that_does_not_fit_is_broken", t_a_tail_that_does_not_fit_is_broken},
            {"a_tail_unlike_its_parts_is_broken_when_it_reaches_the_view",
             t_a_tail_unlike_its_parts_is_broken_when_it_reaches_the_view},
            {"the_reply_echoes_the_connection_once", t_the_reply_echoes_the_connection_once},
            {"an_argument_text_keeps_every_byte_value", t_an_argument_text_keeps_every_byte_value},
            {"user_texts_are_written_as_invtool_wrote_them", t_user_texts_are_written_as_invtool_wrote_them},
            {"a_supplier_text_is_written_as_invtool_wrote_it", t_a_supplier_text_is_written_as_invtool_wrote_it},
            {"a_missing_selector_or_scratch_is_broken", t_a_missing_selector_or_scratch_is_broken},
            {"bad_arguments_with_a_supplier_part_are_broken", t_bad_arguments_with_a_supplier_part_are_broken},
            {"an_unknown_time_never_counts_overdue_days", t_an_unknown_time_never_counts_overdue_days})
