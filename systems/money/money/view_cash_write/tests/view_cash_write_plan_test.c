#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_CASH_ENTRY,
    VOID = MONEY_TOOL_VOID_CASH_ENTRY,
    COUNT = MONEY_TOOL_RECORD_CASH_COUNT,
    TILL = MONEY_TOOL_BOOK_TILL_CASH
};

static const char not_added[] = "Not added: the change could not be recorded.\n";
static const char not_voided[] = "Not voided: the change could not be recorded.\n";
static const char not_recorded[] = "Not recorded: the change could not be recorded.\n";

static bool direct_says(const money_answered_cash_write *answered, const char *tail, const char *expected, bool is_error) {
    const cwb_direct_run *run = cwb_direct_plain(answered, tail);
    core_str_t shown;
    bool shown_error = false;
    if (!cwb_direct_text(run, &shown, &shown_error) || shown_error != is_error) return false;
    return shown.len == strlen(expected) && memcmp(shown.ptr, expected, shown.len) == 0;
}

static void t_the_descriptor_declares_what_the_view_reads_and_emits(ctest_t *test) {
    CHECK_EQ_STR(test, view_cash_write_module.name, "money.view_cash_write");
    CHECK_EQ_U64(test, view_cash_write_module.handler_count, 1);
    CHECK_EQ_U64(test, view_cash_write_module.handlers[0].kind, MONEY_ANSWERED_CASH_WRITE);
    CHECK_EQ_U64(test, view_cash_write_module.handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, view_cash_write_module.handlers[0].emits[0].kind, MONEY_CALL_REPLY);
    CHECK_EQ_U64(test, view_cash_write_module.handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, view_cash_write_module.read_count, 3);
    CHECK_EQ_STR(test, view_cash_write_module.reads[0].selector, "money.ledger_shared");
    CHECK_EQ_STR(test, view_cash_write_module.reads[1].selector, "money.sales_shared");
    CHECK_EQ_STR(test, view_cash_write_module.reads[2].selector, "money.venue");
    CHECK_EQ_U64(test, view_cash_write_module.state_bytes, 0);
    CHECK_EQ_U64(test, view_cash_write_module.scratch_bytes, sizeof(view_cash_write_scratch));
}

static void t_every_answer_gets_one_reply_on_its_connection(ctest_t *test) {
    static const uint16_t tools[] = {ADD, VOID, COUNT, TILL};
    CHECK(test, cwb_open());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        money_answered_cash_write answered = cwb_answered(tools[index], MONEY_WRITE_BAD_ARGUMENTS);
        core_str_t shown;
        bool is_error = false;
        CHECK(test, cwb_answer(&answered, "date: required.", true) == EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&cwb_kit()->bench), 1);
        CHECK(test, cwb_rendered(&shown, &is_error) && is_error);
    }
}

static void t_an_argument_error_is_its_text_and_a_line_end(ctest_t *test) {
    CHECK(test, cwb_open());
    for (uint16_t tool = ADD; tool <= TILL; tool++) {
        money_answered_cash_write answered = cwb_answered(tool, MONEY_WRITE_BAD_ARGUMENTS);
        CHECK(test, cwb_says(&answered, "amount: give euro.", "amount: give euro.\n", true));
    }
}

static void t_a_broken_answer_with_a_text_says_the_text(ctest_t *test) {
    CHECK(test, cwb_open());
    for (uint16_t tool = ADD; tool <= TILL; tool++) {
        money_answered_cash_write answered = cwb_answered(tool, MONEY_WRITE_BROKEN);
        CHECK(test, cwb_says(&answered, "the cash ledger is not available.", "the cash ledger is not available.\n", true));
    }
}

static void t_a_failed_answer_with_no_text_says_it_was_not_recorded(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_BAD_ARGUMENTS);
    CHECK(test, cwb_open());
    CHECK(test, cwb_says(&answered, "", not_added, true));
    answered.outcome = MONEY_WRITE_BROKEN;
    CHECK(test, cwb_says(&answered, "", not_added, true));
    answered.call.ticket.tool = VOID;
    CHECK(test, cwb_says(&answered, "", not_voided, true));
    answered.call.ticket.tool = COUNT;
    CHECK(test, cwb_says(&answered, "", not_recorded, true));
    answered.call.ticket.tool = TILL;
    CHECK(test, cwb_says(&answered, "", not_added, true));
}

static void t_an_outcome_no_tool_gives_says_it_was_not_recorded(ctest_t *test) {
    static const uint8_t outcomes[] = {0, MONEY_WRITE_BROKEN + 1, 200, 255};
    CHECK(test, cwb_open());
    for (size_t index = 0; index < sizeof outcomes; index++) {
        money_answered_cash_write answered = cwb_answered(ADD, outcomes[index]);
        CHECK(test, cwb_says(&answered, "", not_added, true));
        answered.call.ticket.tool = VOID;
        CHECK(test, cwb_says(&answered, "", not_voided, true));
    }
}

static void t_a_tool_that_is_not_a_writing_tool_says_it_was_not_recorded(ctest_t *test) {
    static const uint16_t tools[] = {MONEY_TOOL_GET_NIGHT_INCOME, MONEY_TOOL_LIST_CASH_LEDGER, MONEY_TOOL_LIST_CASH_COUNTS,
                                     MONEY_TOOLS, 159};
    CHECK(test, cwb_open());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        money_answered_cash_write answered = cwb_answered(tools[index], MONEY_WRITE_REFUSED);
        CHECK(test, direct_says(&answered, "", not_recorded, true));
    }
}

static void t_a_change_the_ledger_does_not_hold_says_it_was_not_recorded(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_CHANGED);
    CHECK(test, cwb_open());
    CHECK(test, cwb_says(&answered, "", not_added, true));
    answered.subject = 9;
    CHECK(test, cwb_says(&answered, "", not_added, true));
    answered.call.ticket.tool = VOID;
    CHECK(test, cwb_says(&answered, "", not_voided, true));
    answered.call.ticket.tool = TILL;
    CHECK(test, cwb_says(&answered, "", not_added, true));
    answered.call.ticket.tool = COUNT;
    CHECK(test, cwb_says(&answered, "", not_recorded, true));
    answered.subject = UINT32_MAX;
    CHECK(test, cwb_says(&answered, "", not_recorded, true));
}

static void t_a_till_answer_that_books_nothing_is_an_error_only_for_a_refusal(ctest_t *test) {
    static const bool errors[] = {false, true, false, true, true};
    CHECK(test, cwb_open());
    for (uint8_t reason = MONEY_TILL_NO_RECEIPTS; reason <= MONEY_TILL_TOO_MUCH; reason++) {
        money_answered_cash_write answered = cwb_answered(TILL, MONEY_WRITE_NOT_BOOKED);
        answered.reason = reason;
        CHECK(test, cwb_says(&answered, "Nothing booked: a text.", "Nothing booked: a text.\n", errors[reason - 1u]));
    }
}

static void t_a_till_answer_with_no_reason_or_text_or_tool_is_not_recorded(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(TILL, MONEY_WRITE_NOT_BOOKED);
    CHECK(test, cwb_open());
    CHECK(test, cwb_says(&answered, "text", not_added, true));
    answered.reason = MONEY_TILL_TOO_MUCH + 1;
    CHECK(test, cwb_says(&answered, "text", not_added, true));
    answered.reason = MONEY_TILL_NO_CASH;
    CHECK(test, cwb_says(&answered, "", not_added, true));
    answered.call.ticket.tool = ADD;
    CHECK(test, cwb_says(&answered, "text", not_added, true));
}

static void t_a_text_length_that_disagrees_with_the_tail_says_not_recorded(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_BAD_ARGUMENTS);
    cwb_direct_spec spec = {.answered = &answered, .tail = (const unsigned char *)"text", .tail_bytes = 4, .reads = 3,
                            .with_scratch = true};
    core_str_t shown;
    bool is_error = false;
    CHECK(test, cwb_open());
    answered.text_bytes = 5;
    CHECK(test, cwb_direct_text(cwb_direct(&spec), &shown, &is_error) && is_error);
    CHECK_EQ_STR(test, shown.ptr, not_added);
    answered.text_bytes = 0;
    CHECK(test, cwb_direct_text(cwb_direct(&spec), &shown, &is_error) && is_error);
    CHECK_EQ_STR(test, shown.ptr, not_added);
}

static void t_a_view_without_its_state_or_scratch_still_answers(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(COUNT, MONEY_WRITE_REFUSED);
    cwb_direct_spec spec = {.answered = &answered, .tail = NULL, .tail_bytes = 0, .reads = 3, .with_scratch = false};
    core_str_t shown;
    bool is_error = false;
    CHECK(test, cwb_open());
    CHECK(test, cwb_direct_text(cwb_direct(&spec), &shown, &is_error) && is_error);
    CHECK_EQ_STR(test, shown.ptr, not_recorded);
    spec.with_scratch = true;
    for (uint32_t reads = 0; reads < 3u; reads++) {
        spec.reads = reads;
        CHECK(test, cwb_direct_text(cwb_direct(&spec), &shown, &is_error) && is_error);
        CHECK_EQ_STR(test, shown.ptr, not_recorded);
    }
    spec.reads = 3;
    CHECK(test, cwb_direct_text(cwb_direct(&spec), &shown, &is_error) && is_error);
    CHECK(test, strstr(shown.ptr, "Refused: the count is not valid (reason 0); nothing changed.\n") != NULL);
}

static void t_user_texts_are_written_as_ledgertool_wrote_them(ctest_t *test) {
    static unsigned char tail[256];
    static unsigned char expected[257];
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_BAD_ARGUMENTS);
    cwb_direct_spec spec = {.answered = &answered, .tail = tail, .tail_bytes = 256, .reads = 3, .with_scratch = true};
    core_str_t shown;
    bool is_error = false;
    CHECK(test, cwb_open());
    for (size_t index = 0; index < 256u; index++) tail[index] = (unsigned char)index;
    memcpy(expected, tail, 256);
    expected[256] = '\n';
    answered.text_bytes = 256;
    CHECK(test, cwb_direct_text(cwb_direct(&spec), &shown, &is_error) && is_error);
    CHECK_EQ_U64(test, shown.len, 257);
    CHECK(test, memcmp(shown.ptr, expected, 257) == 0);
}

static void t_stored_texts_of_every_byte_are_written_as_they_are(ctest_t *test) {
    static unsigned char counterparty[33];
    static unsigned char line[200];
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_CHANGED);
    cwb_entry entry = cwb_plain("2026-12-03", LEDGER_SHARED_OUT, 700);
    core_str_t shown;
    bool is_error = false;
    CHECK(test, cwb_open());
    for (size_t index = 0; index < 32u; index++) counterparty[index] = (unsigned char)(0xC0u + index);
    counterparty[32] = 0;
    entry.counterparty = (const char *)counterparty;
    entry.note = "n";
    answered.subject = cwb_stage_entry(&entry);
    CHECK(test, answered.subject == 1u && cwb_publish());
    CHECK(test, cwb_answer(&answered, "", true) == EVTEST_OK && cwb_rendered(&shown, &is_error) && !is_error);
    memcpy(line, " | ", 3);
    memcpy(line + 3, counterparty, 32);
    memcpy(line + 35, " | balance", 10);
    CHECK(test, shown.len > 45u);
    CHECK(test, strstr(shown.ptr, (const char *)line) != NULL);
}

static bool ends_with(core_str_t shown, const char *suffix) {
    size_t length = strlen(suffix);
    return shown.len >= length && memcmp(shown.ptr + shown.len - length, suffix, length) == 0;
}

static void t_stored_extremes_change_nothing_but_the_words(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(COUNT, MONEY_WRITE_REFUSED);
    core_str_t shown;
    bool is_error = false;
    CHECK(test, cwb_open());
    answered.counted_cents = INT32_MIN;
    answered.night = INT32_MIN;
    answered.flags = 255;
    answered.replaces = UINT32_MAX;
    for (uint16_t reason = 0; reason < 256u; reason++) {
        answered.reason = (uint8_t)reason;
        for (uint16_t tool = ADD; tool <= TILL; tool++) {
            answered.call.ticket.tool = tool;
            answered.subject = reason % 2u == 0u ? UINT32_MAX : 1u;
            CHECK(test, cwb_direct_text(cwb_direct_plain(&answered, ""), &shown, &is_error));
            CHECK(test, is_error && (ends_with(shown, "hanged.\n") || ends_with(shown, "changed.\n")));
        }
    }
}

static void t_a_night_past_the_calendar_is_shown_as_the_last_night(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_REFUSED);
    core_str_t shown;
    bool is_error = false;
    CHECK(test, cwb_open());
    answered.reason = VIEW_CASH_WRITE_REASON_BEFORE_COUNT;
    answered.night = INT32_MAX;
    CHECK(test, cwb_direct_text(cwb_direct_plain(&answered, ""), &shown, &is_error) && is_error);
    CHECK(test, strncmp(shown.ptr, "Refused: an entry for night 2199-", 33) == 0);
    answered.night = INT32_MIN;
    CHECK(test, cwb_direct_text(cwb_direct_plain(&answered, ""), &shown, &is_error) && is_error);
    CHECK(test, strncmp(shown.ptr, "Refused: an entry for night 1970-01-01 would come before count 0 of 1970-01-01", 78) == 0);
}

static void t_counters_past_the_tables_are_read_through_the_selectors(ctest_t *test) {
    money_ledger_shared_ledger *ledger = NULL;
    core_str_t shown;
    bool is_error = false;
    CHECK(test, cwb_open());
    ledger = cwb_staged();
    ledger->n_entries = UINT32_MAX;
    ledger->n_counts = UINT32_MAX;
    ledger->n_voids = UINT32_MAX;
    ledger->pool_used = UINT32_MAX;
    CHECK(test, cwb_publish());
    for (uint16_t outcome = MONEY_WRITE_CHANGED; outcome <= MONEY_WRITE_REFUSED; outcome++) {
        for (uint16_t tool = ADD; tool <= TILL; tool++) {
            money_answered_cash_write answered = cwb_answered(tool, (uint8_t)outcome);
            answered.subject = 6144;
            answered.reason = (uint8_t)(tool == VOID ? 5 : 8);
            CHECK(test, cwb_direct_text(cwb_direct_plain(&answered, ""), &shown, &is_error));
        }
    }
}

static void t_a_stored_entry_of_an_unknown_kind_shows_empty_names(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_CHANGED);
    cwb_entry shop = cwb_plain("2026-12-03", LEDGER_SHARED_OUT, 700);
    core_str_t shown;
    bool is_error = false;
    shop.counterparty = "Shop";
    CHECK(test, cwb_open() && cwb_stage_entry(&shop) == 1u);
    cwb_staged()->entries[0].kind = 200;
    cwb_staged()->entries[0].category = 201;
    cwb_staged()->entries[0].till = 99;
    cwb_staged()->entries[0].amount_cents = INT32_MIN;
    CHECK(test, cwb_publish());
    answered.subject = 1;
    CHECK(test, cwb_direct_text(cwb_direct_plain(&answered, ""), &shown, &is_error) && !is_error);
    CHECK(test, strstr(shown.ptr, "2026-12-03 entry 1: out -21474836.48 | / | till  | Shop | balance") != NULL);
}

CTEST_SUITE("view_cash_write_plan",
            {"the_descriptor_declares_what_the_view_reads_and_emits",
             t_the_descriptor_declares_what_the_view_reads_and_emits},
            {"every_answer_gets_one_reply_on_its_connection", t_every_answer_gets_one_reply_on_its_connection},
            {"an_argument_error_is_its_text_and_a_line_end", t_an_argument_error_is_its_text_and_a_line_end},
            {"a_broken_answer_with_a_text_says_the_text", t_a_broken_answer_with_a_text_says_the_text},
            {"a_failed_answer_with_no_text_says_it_was_not_recorded",
             t_a_failed_answer_with_no_text_says_it_was_not_recorded},
            {"an_outcome_no_tool_gives_says_it_was_not_recorded", t_an_outcome_no_tool_gives_says_it_was_not_recorded},
            {"a_tool_that_is_not_a_writing_tool_says_it_was_not_recorded",
             t_a_tool_that_is_not_a_writing_tool_says_it_was_not_recorded},
            {"a_change_the_ledger_does_not_hold_says_it_was_not_recorded",
             t_a_change_the_ledger_does_not_hold_says_it_was_not_recorded},
            {"a_till_answer_that_books_nothing_is_an_error_only_for_a_refusal",
             t_a_till_answer_that_books_nothing_is_an_error_only_for_a_refusal},
            {"a_till_answer_with_no_reason_or_text_or_tool_is_not_recorded",
             t_a_till_answer_with_no_reason_or_text_or_tool_is_not_recorded},
            {"a_text_length_that_disagrees_with_the_tail_says_not_recorded",
             t_a_text_length_that_disagrees_with_the_tail_says_not_recorded},
            {"a_view_without_its_state_or_scratch_still_answers", t_a_view_without_its_state_or_scratch_still_answers},
            {"user_texts_are_written_as_ledgertool_wrote_them", t_user_texts_are_written_as_ledgertool_wrote_them},
            {"stored_texts_of_every_byte_are_written_as_they_are", t_stored_texts_of_every_byte_are_written_as_they_are},
            {"stored_extremes_change_nothing_but_the_words", t_stored_extremes_change_nothing_but_the_words},
            {"counters_past_the_tables_are_read_through_the_selectors", t_counters_past_the_tables_are_read_through_the_selectors},
            {"a_stored_entry_of_an_unknown_kind_shows_empty_names", t_a_stored_entry_of_an_unknown_kind_shows_empty_names},
            {"a_night_past_the_calendar_is_shown_as_the_last_night", t_a_night_past_the_calendar_is_shown_as_the_last_night})
