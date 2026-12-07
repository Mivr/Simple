#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_files/tests/view_files_bench.h"
#include "systems/money/invoices/view_list/view_list.h"

enum { REPLY_BYTES = 70000, TOOLS = 9, OUTCOMES = 5 };

typedef struct counting_run {
    unsigned char bytes[REPLY_BYTES];
    uint32_t commits;
    uint32_t reserves;
} counting_run;

static _Alignas(16) unsigned char list_scratch[sizeof(view_list_scratch)];

static unsigned char *counting_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    counting_run *run = out->host;
    (void)kind;
    run->reserves++;
    return len > sizeof run->bytes ? NULL : run->bytes;
}

static void counting_commit(ev_out *out) {
    counting_run *run = out->host;
    run->commits++;
}

static void *counting_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = (uint32_t)sizeof list_scratch;
    memset(list_scratch, 0, sizeof list_scratch);
    return list_scratch;
}

static uint32_t replies_of(const ev_module *module, const void *payload, uint32_t payload_bytes) {
    static counting_run run;
    ev_view_read reads[4] = {{.state = vfb_invoices(), .bytes = sizeof(money_invoices_slice)},
                             {.state = vfb_ledger(), .bytes = sizeof(money_ledger_shared_ledger)},
                             {.state = vfb_bank(), .bytes = sizeof(money_bank_bank)},
                             {.state = vfb_venue(), .bytes = sizeof(money_venue_venue)}};
    ev_view view = {.tail = NULL, .tail_bytes = 0, .reads = reads, .read_count = 4};
    ev_out out = {.reserve = counting_reserve, .commit = counting_commit, .host = &run, .scratch = counting_scratch};
    ev_head head = {.len = payload_bytes, .kind = module->handlers[0].kind, .seq = 1, .time_us = 0};
    memset(&run, 0, sizeof run);
    module->handlers[0].handle(&view, &head, payload, &out);
    return run.commits;
}

static void t_the_module_declares_its_handler_and_reads(ctest_t *test) {
    const ev_module *module = &view_files_module;
    CHECK_EQ_STR(test, module->name, "invoices.view_files");
    CHECK_EQ_U64(test, module->handler_count, 1);
    CHECK_EQ_U64(test, module->handlers[0].kind, INVOICES_ANSWERED_FILES);
    CHECK_EQ_U64(test, module->handlers[0].least, sizeof(invoices_answered_files));
    CHECK(test, module->handlers[0].entry == &invoices_answered_files_entry);
    CHECK_EQ_U64(test, module->handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, module->handlers[0].emits[0].kind, INVOICES_CALL_REPLY);
    CHECK_EQ_U64(test, module->handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, module->read_count, 4);
    CHECK_EQ_STR(test, module->reads[0].selector, "money.invoices");
    CHECK_EQ_STR(test, module->reads[1].selector, "money.ledger_shared");
    CHECK_EQ_STR(test, module->reads[2].selector, "money.bank");
    CHECK_EQ_STR(test, module->reads[3].selector, "money.venue");
    CHECK_EQ_U64(test, module->scratch_bytes, 0);
    CHECK_EQ_U64(test, module->state_bytes, 0);
    CHECK_EQ_U64(test, module->selector_count, 0);
}

static void t_the_module_opens_in_the_kit_with_the_shared_selectors(ctest_t *test) {
    CHECK(test, vfb_reset());
    CHECK(test, !evtest_kit_spoiled(vfb_kit()));
}

static void t_a_files_answer_for_another_tool_gets_the_broken_text(ctest_t *test) {
    CHECK(test, vfb_reset());
    for (uint16_t tool = VIEW_FILES_TOOL_SUBMIT_READING + 1u; tool <= CALL_TOOL_MAX && tool < 40u; tool++) {
        for (uint8_t outcome = INVOICES_OUTCOME_READ; outcome <= INVOICES_OUTCOME_BROKEN; outcome++) {
            invoices_answered_files answered = vfb_answered(tool, outcome);
            CHECK_EQ_U64(test, replies_of(&view_files_module, &answered, sizeof answered), 1);
        }
    }
}

static const ev_module *owner_of(uint16_t tool, uint32_t *owners) {
    const ev_module *views[2] = {&view_files_module, &view_list_module};
    uint16_t kind = tool <= VIEW_FILES_TOOL_SUBMIT_READING ? INVOICES_ANSWERED_FILES : INVOICES_ANSWERED_LIST;
    const ev_module *found = NULL;
    *owners = 0;
    for (size_t index = 0; index < 2u; index++) {
        if (views[index]->handlers[0].kind != kind) continue;
        found = views[index];
        (*owners)++;
    }
    return found;
}

static uint32_t replies_for(const ev_module *view, uint16_t tool, uint8_t outcome) {
    invoices_answered_files files = vfb_answered(tool, outcome);
    invoices_answered_list list = {.call = files.call, .outcome = outcome};
    if (view->handlers[0].kind == INVOICES_ANSWERED_FILES) return replies_of(view, &files, sizeof files);
    return replies_of(view, &list, sizeof list);
}

static void t_the_two_views_answer_every_outcome_of_every_tool_once(ctest_t *test) {
    CHECK(test, vfb_reset());
    for (uint16_t tool = 0; tool < TOOLS; tool++) {
        uint32_t owners = 0;
        const ev_module *owner = owner_of(tool, &owners);
        CHECK_EQ_U64(test, owners, 1);
        for (uint8_t outcome = INVOICES_OUTCOME_READ; outcome <= INVOICES_OUTCOME_BROKEN && owner != NULL; outcome++) {
            CHECK_EQ_U64(test, replies_for(owner, tool, outcome), 1);
        }
    }
}

static void t_the_file_tools_are_the_first_three_rows_of_the_table(ctest_t *test) {
    CHECK_EQ_U64(test, VIEW_FILES_TOOL_SUBMIT_FILE, 0);
    CHECK_EQ_U64(test, VIEW_FILES_TOOL_LIST_FILES, 1);
    CHECK_EQ_U64(test, VIEW_FILES_TOOL_SUBMIT_READING, 2);
    CHECK_EQ_U64(test, VIEW_LIST_TOOL_LIST, VIEW_FILES_TOOL_SUBMIT_READING + 1u);
    CHECK_EQ_U64(test, VIEW_LIST_TOOL_MARK + 1u, INVOICES_TOOLS);
}

CTEST_SUITE("view_files_module",
            {"the_module_declares_its_handler_and_reads", t_the_module_declares_its_handler_and_reads},
            {"the_module_opens_in_the_kit_with_the_shared_selectors", t_the_module_opens_in_the_kit_with_the_shared_selectors},
            {"a_files_answer_for_another_tool_gets_the_broken_text", t_a_files_answer_for_another_tool_gets_the_broken_text},
            {"the_two_views_answer_every_outcome_of_every_tool_once", t_the_two_views_answer_every_outcome_of_every_tool_once},
            {"the_file_tools_are_the_first_three_rows_of_the_table", t_the_file_tools_are_the_first_three_rows_of_the_table})
