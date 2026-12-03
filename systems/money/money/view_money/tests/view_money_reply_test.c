#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

static const char unavailable[] = "the money data is not available.\n";

static vmb_direct_run run;

static bool one_reply_for(uint16_t tool, uint8_t outcome) {
    money_answered_money answered = vmb_answered(tool, outcome);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.night = answered.first_night = answered.last_night = vmb_night("2026-12-04");
    if (vmb_deliver(&answered, "x") != EVTEST_OK) return false;
    if (evtest_output_count(vmb_get()) != 1u) return false;
    if (!evtest_output(vmb_get(), 0, &head, &payload) || head.kind != MONEY_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == 0x1122334455667788u && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, vmb_reset() && vmb_example_week() && vmb_publish() == EVTEST_OK);
    vmb_hold(true);
    for (uint16_t tool = 0; tool <= MONEY_TOOLS_OF_MONEY; tool++) {
        for (uint16_t outcome = 0; outcome <= UINT8_MAX; outcome += 3u) CHECK(test, one_reply_for(tool, (uint8_t)outcome));
    }
    for (uint16_t outcome = 0; outcome <= MONEY_OUTCOME_BROKEN + 1u; outcome++) {
        for (uint16_t tool = 0; tool < MONEY_TOOLS_OF_MONEY; tool++) CHECK(test, one_reply_for(tool, (uint8_t)outcome));
    }
    vmb_hold(false);
}

static void t_an_argument_text_is_the_tail_with_a_newline_and_an_error(ctest_t *test) {
    CHECK(test, vmb_reset());
    for (uint16_t tool = 0; tool < MONEY_TOOLS_OF_MONEY; tool++) {
        money_answered_money answered = vmb_answered(tool, MONEY_OUTCOME_BAD_ARGUMENTS);
        const vmb_reply reply = {true, "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"};
        CHECK(test, vmb_reply_is(&answered, "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", &reply));
    }
}

static void t_an_empty_argument_text_is_a_newline(ctest_t *test) {
    money_answered_money answered = vmb_answered(MONEY_TOOL_LIST_INCOME, MONEY_OUTCOME_BAD_ARGUMENTS);
    const vmb_reply reply = {true, "\n"};
    CHECK(test, vmb_reset() && vmb_reply_is(&answered, "", &reply));
}

static void t_a_broken_answer_gives_the_unavailable_text_for_every_tool(ctest_t *test) {
    const uint16_t tools[] = {0, 1, 2, 3, 10, 11, 100, 159};
    const vmb_reply reply = {true, unavailable};
    CHECK(test, vmb_reset());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        money_answered_money answered = vmb_answered(tools[index], MONEY_OUTCOME_BROKEN);
        CHECK(test, vmb_reply_is(&answered, "the money data is not available.", &reply));
        CHECK(test, vmb_reply_is(&answered, "", &reply));
    }
}

static void t_outcomes_a_tool_cannot_give_are_broken(ctest_t *test) {
    const vmb_reply reply = {true, unavailable};
    const uint8_t outcomes[] = {0, MONEY_OUTCOME_CHANGED, MONEY_OUTCOME_UNCHANGED, MONEY_OUTCOME_REFUSED, 7, 200};
    const uint8_t set_outcomes[] = {0, MONEY_OUTCOME_READ, MONEY_OUTCOME_BROKEN, 7, 200};
    CHECK(test, vmb_reset());
    for (size_t index = 0; index < sizeof outcomes; index++) {
        money_answered_money get = vmb_get_night("2026-12-04");
        money_answered_money list = vmb_list("2026-12-04", "2026-12-05", 0);
        get.outcome = list.outcome = outcomes[index];
        CHECK(test, vmb_reply_is(&get, "", &reply) && vmb_reply_is(&list, "", &reply));
    }
    for (size_t index = 0; index < sizeof set_outcomes; index++) {
        money_answered_money set = vmb_set(set_outcomes[index], "2026-12-04");
        CHECK(test, vmb_reply_is(&set, "", &reply));
    }
}

static void t_a_read_with_an_invalid_night_or_range_is_broken(ctest_t *test) {
    const vmb_reply reply = {true, unavailable};
    money_answered_money get = vmb_get_night("2026-12-04");
    money_answered_money list = vmb_list("2026-12-04", "2026-12-05", 0);
    CHECK(test, vmb_reset());
    get.night = MONEY_NIGHT_MIN - 1;
    CHECK(test, vmb_reply_is(&get, "", &reply));
    get.night = MONEY_NIGHT_MAX + 1;
    CHECK(test, vmb_reply_is(&get, "", &reply));
    get.night = INT32_MIN;
    CHECK(test, vmb_reply_is(&get, "", &reply));
    list.offset = MONEY_LIST_OFFSET_MAX + 1;
    CHECK(test, vmb_reply_is(&list, "", &reply));
    list.offset = 0;
    list.last_night = list.first_night - 1;
    CHECK(test, vmb_reply_is(&list, "", &reply));
    list.last_night = list.first_night + VIEW_MONEY_NIGHTS_MAX;
    CHECK(test, vmb_reply_is(&list, "", &reply));
    list.first_night = MONEY_NIGHT_MIN - 1;
    list.last_night = MONEY_NIGHT_MIN;
    CHECK(test, vmb_reply_is(&list, "", &reply));
    list.first_night = MONEY_NIGHT_MAX;
    list.last_night = MONEY_NIGHT_MAX + 1;
    CHECK(test, vmb_reply_is(&list, "", &reply));
}

static void t_the_edges_of_the_nights_and_of_the_range_are_read(ctest_t *test) {
    money_answered_money first = vmb_get_night("2000-01-01");
    money_answered_money last = vmb_get_night("2099-12-31");
    money_answered_money list = vmb_list("2099-11-01", "2099-12-31", MONEY_LIST_OFFSET_MAX);
    CHECK(test, vmb_reset());
    CHECK(test, vmb_shows(&first) && vmb_has("Night 2000-01-01 (Saturday)") && !vmb_is_error());
    CHECK(test, vmb_shows(&last) && vmb_has("Night 2099-12-31 (Thursday)") && !vmb_is_error());
    CHECK(test, vmb_shows(&list) && vmb_text_is("0 nights from 2099-11-01 to 2099-12-31 with income, a forecast or an "
                                                "event. Amounts in EUR, gross (VAT included); income does not include "
                                                "tips.\n"));
}

static void t_a_tail_unlike_text_bytes_is_broken(ctest_t *test) {
    money_answered_money answered = vmb_get_night("2026-12-04");
    core_str_t text;
    bool is_error = false;
    CHECK(test, vmb_reset());
    answered.text_bytes = 3;
    vmb_direct(&answered, "", 0, &run);
    CHECK(test, vmb_direct_text(&run, &text, &is_error) && is_error && text.len == strlen(unavailable));
    answered.text_bytes = 0;
    vmb_direct(&answered, "abc", 3, &run);
    CHECK(test, vmb_direct_text(&run, &text, &is_error) && is_error && text.len == strlen(unavailable));
    vmb_direct(&answered, "", 0, &run);
    CHECK(test, vmb_direct_text(&run, &text, &is_error) && !is_error && text.len > strlen(unavailable));
}

static void t_a_missing_selector_is_broken(ctest_t *test) {
    money_answered_money answered = vmb_get_night("2026-12-04");
    core_str_t text;
    bool is_error = false;
    CHECK(test, vmb_reset());
    for (uint32_t missing = 1; missing <= 3; missing++) {
        run.reads_missing = missing;
        vmb_direct(&answered, "", 0, &run);
        CHECK(test, vmb_direct_text(&run, &text, &is_error) && is_error && text.len == strlen(unavailable));
    }
}

static void t_an_unknown_call_time_counts_as_the_epoch(ctest_t *test) {
    money_answered_money answered = vmb_get_night("2026-12-10");
    CHECK(test, vmb_reset() && vmb_example_week());
    vmb_set_time_us(INT64_MIN);
    CHECK(test, vmb_shows(&answered) && vmb_has("not started; it starts 2026-12-10 12:00.\n") && !vmb_has("Difference"));
    vmb_set_time_us(0);
    CHECK(test, vmb_shows(&answered) && vmb_has("not started; it starts 2026-12-10 12:00.\n") && !vmb_has("Difference"));
}

static void t_the_call_time_is_the_head_time_of_the_answer(ctest_t *test) {
    money_answered_money answered = vmb_get_night("2026-12-10");
    CHECK(test, vmb_reset() && vmb_example_week());
    vmb_set_now(vmb_night_start("2026-12-10") - 1);
    CHECK(test, vmb_shows(&answered) && vmb_has("not started;"));
    vmb_set_now(vmb_night_start("2026-12-10"));
    CHECK(test, vmb_shows(&answered) && vmb_has("Difference to expected so far:"));
    vmb_set_time_us(vmb_night_start("2026-12-10") * 1000000 - 1);
    CHECK(test, vmb_shows(&answered) && vmb_has("not started;"));
}

static void t_the_module_reads_three_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, view_money_module.read_count, 3u);
    CHECK_EQ_STR(test, view_money_module.reads[0].selector, "money.sales_shared");
    CHECK_EQ_STR(test, view_money_module.reads[1].selector, "money.venue");
    CHECK_EQ_STR(test, view_money_module.reads[2].selector, "money.forecast");
    CHECK_EQ_U64(test, view_money_module.handler_count, 1u);
    CHECK_EQ_U64(test, view_money_module.handlers[0].kind, MONEY_ANSWERED_MONEY);
    CHECK_EQ_U64(test, view_money_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, view_money_module.handlers[0].emits[0].kind, MONEY_CALL_REPLY);
    CHECK_EQ_U64(test, view_money_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, view_money_module.state_bytes, 0u);
    CHECK_EQ_U64(test, view_money_module.scratch_bytes, 0u);
}

CTEST_SUITE("view_money_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"an_argument_text_is_the_tail_with_a_newline_and_an_error",
             t_an_argument_text_is_the_tail_with_a_newline_and_an_error},
            {"an_empty_argument_text_is_a_newline", t_an_empty_argument_text_is_a_newline},
            {"a_broken_answer_gives_the_unavailable_text_for_every_tool",
             t_a_broken_answer_gives_the_unavailable_text_for_every_tool},
            {"outcomes_a_tool_cannot_give_are_broken", t_outcomes_a_tool_cannot_give_are_broken},
            {"a_read_with_an_invalid_night_or_range_is_broken", t_a_read_with_an_invalid_night_or_range_is_broken},
            {"the_edges_of_the_nights_and_of_the_range_are_read", t_the_edges_of_the_nights_and_of_the_range_are_read},
            {"a_tail_unlike_text_bytes_is_broken", t_a_tail_unlike_text_bytes_is_broken},
            {"a_missing_selector_is_broken", t_a_missing_selector_is_broken},
            {"an_unknown_call_time_counts_as_the_epoch", t_an_unknown_call_time_counts_as_the_epoch},
            {"the_call_time_is_the_head_time_of_the_answer", t_the_call_time_is_the_head_time_of_the_answer},
            {"the_module_reads_three_selectors_and_emits_one_kind", t_the_module_reads_three_selectors_and_emits_one_kind})
