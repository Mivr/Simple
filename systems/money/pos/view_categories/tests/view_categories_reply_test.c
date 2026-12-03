#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

static void t_one_reply_is_given_for_each_answer(ctest_t *test) {
    pos_answered_categories answered = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    CHECK(test, vc_menu());
    CHECK(test, vc_deliver(&answered, NULL, 0) == EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&vc_kit()->bench), 1);
    CHECK(test, evtest_output(&vc_kit()->bench, 0, &head, &payload) && head.kind == POS_CALL_REPLY);
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.conn, 0x1122334455667788u);
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_U64(test, fixed.overflow, 0);
}

static void t_a_refusal_is_flagged_as_an_error(ctest_t *test) {
    pos_answered_categories refused = vc_answered(POS_TOOL_ADD_CATEGORY, POS_OUTCOME_REFUSED);
    pos_answered_categories changed = vc_answered(POS_TOOL_ADD_CATEGORY, POS_OUTCOME_CHANGED);
    pos_answered_categories dropped = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_DROPPED);
    pos_answered_categories kept = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_NOT_REMOVABLE);
    CHECK(test, vc_menu());
    refused.reason = POS_REJECT_BAD_NAME;
    kept.reason = POS_REMOVE_GONE;
    kept.group = VC_SPECIALS;
    CHECK(test, vc_says_error(&refused, "", "Refused: the name is not valid text."));
    CHECK(test, vc_says(&changed, "", "Requested; not yet on the POS.\n"));
    CHECK(test, vc_says(&dropped, "", "Removed; the POS had refused to add it, so it never reached the POS."));
    CHECK(test, vc_says_error(&kept, "", "Refused: category 15 is gone from the POS."));
}

static void t_the_descriptor_names_what_the_module_handles_and_reads(ctest_t *test) {
    CHECK_EQ_STR(test, view_categories_module.name, "pos.view_categories");
    CHECK_EQ_U64(test, view_categories_module.handler_count, 1);
    CHECK_EQ_U64(test, view_categories_module.handlers[0].kind, POS_ANSWERED_CATEGORIES);
    CHECK_EQ_U64(test, view_categories_module.handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, view_categories_module.handlers[0].emits[0].kind, POS_CALL_REPLY);
    CHECK_EQ_U64(test, view_categories_module.handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, view_categories_module.read_count, 1);
    CHECK_EQ_STR(test, view_categories_module.reads[0].selector, "pos.menu");
    CHECK_EQ_U64(test, view_categories_module.reads[0].bytes, sizeof(items_menu));
    CHECK_EQ_U64(test, view_categories_module.state_bytes, 0);
    CHECK_EQ_U64(test, view_categories_module.scratch_bytes, sizeof(view_categories_scratch));
}

CTEST_SUITE("view_categories_reply",
            {"one_reply_is_given_for_each_answer", t_one_reply_is_given_for_each_answer},
            {"a_refusal_is_flagged_as_an_error", t_a_refusal_is_flagged_as_an_error},
            {"the_descriptor_names_what_the_module_handles_and_reads",
             t_the_descriptor_names_what_the_module_handles_and_reads})
