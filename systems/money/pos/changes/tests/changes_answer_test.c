#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"
#include "systems/money/pos/changes/tests/changes_direct.h"

static direct_sink sink;

static unsigned answers_of(uint16_t kind) {
    unsigned count = 0;
    for (uint32_t index = 0; index < changes_bench_outputs(); index++) count += bench_kind(index) == kind ? 1u : 0u;
    return count;
}

static void t_an_accepted_add_answers_changed_with_the_new_key(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 350, BENCH_SOFT);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, bench_answered_products()->outcome, POS_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_answered_products()->key, 5);
    CHECK_EQ_U64(test, bench_answered_products()->group, BENCH_SOFT);
    CHECK_EQ_U64(test, bench_answered_products()->reason, 0);
    CHECK_EQ_U64(test, bench_answered_products()->text_bytes, 0);
}

static void t_a_refused_add_answers_refused_with_the_reason(ctest_t *test) {
    pos_request_add add = changes_bench_add("gin TONIC", 650, BENCH_COCKTAILS);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request_add(&add), 1);
    CHECK_EQ_U64(test, bench_answered_products()->outcome, POS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_answered_products()->reason, POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_answered_products()->other, 1);
    CHECK_EQ_U64(test, bench_answered_products()->key, 0);
    CHECK_EQ_U64(test, bench_answered_products()->group, BENCH_COCKTAILS);
}

static void t_a_refused_add_echoes_the_tax_group_and_the_unit(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 350, BENCH_SOFT);
    add.tax_group = 8;
    add.unit = 6;
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request_add(&add), 1);
    CHECK_EQ_U64(test, bench_answered_products()->reason, POS_REJECT_UNKNOWN_TAX_GROUP);
    CHECK_EQ_U64(test, bench_answered_products()->tax_group, 8);
    CHECK_EQ_U64(test, bench_answered_products()->unit, 6);
}

static void t_an_update_answers_changed_and_names_the_product(ctest_t *test) {
    pos_request_change request = bench_reprice(2, 220);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&request), 1);
    CHECK_EQ_U64(test, bench_answered_products()->outcome, POS_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_answered_products()->key, 2);
    CHECK_EQ_U64(test, bench_answered_products()->group, 0);
}

static void t_an_update_equal_to_the_view_answers_unchanged(ctest_t *test) {
    pos_request_change request = bench_reprice(1, 650);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&request), 1);
    CHECK_EQ_U64(test, bench_answered_products()->outcome, POS_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, bench_answered_products()->reason, POS_REJECT_NO_CHANGE);
    CHECK_EQ_U64(test, bench_answered_products()->key, 1);
    CHECK_EQ_U64(test, bench_menu()->n_rejected, 1);
}

static void t_a_refused_update_answers_the_product_and_the_category(ctest_t *test) {
    pos_request_change request = bench_regroup(1, 99);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&request), 1);
    CHECK_EQ_U64(test, bench_answered_products()->outcome, POS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_answered_products()->reason, POS_REJECT_UNKNOWN_GROUP);
    CHECK_EQ_U64(test, bench_answered_products()->key, 1);
    CHECK_EQ_U64(test, bench_answered_products()->group, 99);
}

static void t_retiring_a_failed_add_answers_dropped(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    pos_request_change retire = changes_bench_sales(5, 1);
    CHECK(test, bench_open_menu());
    (void)bench_request_add(&add);
    (void)changes_bench_refused(1, 1, "Duplicate number");
    CHECK_EQ_U64(test, bench_request(&retire), 1);
    CHECK_EQ_U64(test, bench_answered_products()->outcome, POS_OUTCOME_DROPPED);
    CHECK_EQ_U64(test, bench_answered_products()->key, 5);
}

static void t_a_category_add_answers_changed_with_the_local_ref(ctest_t *test) {
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->outcome, POS_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_answered_categories()->group, BENCH_FIRST_LOCAL);
    CHECK_EQ_U64(test, bench_answered_categories()->other, 0);
}

static void t_a_refused_category_add_answers_the_clashing_category(ctest_t *test) {
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_category_add("hot DRINKS"), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->outcome, POS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_answered_categories()->reason, POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_answered_categories()->other, BENCH_HOT);
    CHECK_EQ_U64(test, bench_answered_categories()->group, 0);
}

static void t_a_category_change_answers_changed_unchanged_and_refused(ctest_t *test) {
    pos_request_category_change same = bench_category_rename(BENCH_HOT, "Hot drinks");
    pos_request_category_change moved = bench_category_rename(BENCH_HOT, "Топли");
    pos_request_category_change clash = bench_category_rename(BENCH_HOT, "безалкохолни");
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_category_change(&same), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->outcome, POS_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, bench_answered_categories()->group, BENCH_HOT);
    CHECK_EQ_U64(test, bench_category_change(&clash), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->outcome, POS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_answered_categories()->other, BENCH_SOFT);
    CHECK_EQ_U64(test, bench_category_change(&moved), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->outcome, POS_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_answered_categories()->group, BENCH_HOT);
}

static void t_a_discard_answers_dropped_or_refused_with_the_category(ctest_t *test) {
    CHECK(test, bench_open_menu());
    (void)bench_category_add("Ядки");
    CHECK_EQ_U64(test, bench_category_discard(BENCH_FIRST_LOCAL), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->outcome, POS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_answered_categories()->reason, POS_REJECT_NOT_DISCARDABLE);
    CHECK_EQ_U64(test, bench_answered_categories()->other, BENCH_FIRST_LOCAL);
    (void)bench_category_refused(1, 1, "Server error");
    CHECK_EQ_U64(test, bench_category_discard(BENCH_FIRST_LOCAL), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->outcome, POS_OUTCOME_DROPPED);
    CHECK_EQ_U64(test, bench_answered_categories()->group, BENCH_FIRST_LOCAL);
}

static void t_every_request_ends_in_one_answer_that_copies_the_call(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 350, BENCH_SOFT);
    pos_request_change bad = bench_reprice(99, 1);
    CHECK(test, bench_open_listed());
    (void)bench_request_add(&add);
    CHECK_EQ_U64(test, answers_of(POS_ANSWERED_PRODUCTS), 1);
    CHECK_EQ_MEM(test, &bench_answered_products()->call, sizeof add.call, &add.call, sizeof add.call);
    (void)bench_request(&bad);
    CHECK_EQ_U64(test, bench_kind(changes_bench_outputs() - 1u), POS_ANSWERED_PRODUCTS);
    CHECK_EQ_U64(test, answers_of(POS_ANSWERED_PRODUCTS), 1);
    (void)bench_category_add("Ядки");
    CHECK_EQ_U64(test, bench_kind(changes_bench_outputs() - 1u), POS_ANSWERED_CATEGORIES);
    CHECK_EQ_U64(test, bench_answered_categories()->call.ticket.tool, POS_TOOL_ADD_CATEGORY);
    (void)bench_category_discard(0);
    CHECK_EQ_U64(test, answers_of(POS_ANSWERED_CATEGORIES), 1);
    CHECK_EQ_U64(test, bench_answered_categories()->call.ticket.tool, POS_TOOL_REMOVE_CATEGORY);
}

static unsigned direct_outputs(uint16_t kind, const void *payload, uint32_t bytes) {
    direct_call run = {.kind = kind, .payload = payload, .payload_bytes = bytes, .menu = bench_menu()};
    changes_direct_run(&run, &sink);
    return sink.commits;
}

static void t_a_call_outside_its_ranges_is_dropped_with_no_answer(ctest_t *test) {
    pos_request_category_discard request = {.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY), .group = BENCH_HOT};
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 2);
    request.call.ticket.tool = CALL_TOOL_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
    request.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY);
    request.call.ticket.caller = 0;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
    request.call.ticket.caller = CALL_CALLER_LOGGED + 1;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
    request.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY);
    request.call.ticket.reserved = 1;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
}

static void t_a_call_with_a_bad_address_or_size_is_dropped(ctest_t *test) {
    pos_request_category_discard request = {.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY), .group = BENCH_HOT};
    CHECK(test, bench_open_menu());
    request.call.address.system = 0;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
    request.call.address.system = CALL_SYSTEM_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
    request.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY);
    request.call.address.slot = 0;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
    request.call.address.slot = CALL_SLOT_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
    request.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY);
    request.call.args_bytes = CALL_ARGS_MAX + 1;
    CHECK_EQ_U64(test, direct_outputs(POS_REQUEST_CATEGORY_DISCARD, &request, sizeof request), 0);
}

static void t_a_request_without_the_menu_answers_broken(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 350, BENCH_SOFT);
    pos_request_category_add category = bench_category_add_request("Ядки", POS_CATEGORY_FIELD_NAME, 0);
    direct_call run = {.kind = POS_REQUEST_ADD, .payload = &add, .payload_bytes = sizeof add, .menu = NULL};
    pos_answered_products answered;
    changes_direct_run(&run, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    CHECK_EQ_U64(test, direct_kind(&sink, 0), POS_ANSWERED_PRODUCTS);
    memcpy(&answered, sink.bytes[0], sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, POS_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, answered.text_bytes, 28);
    CHECK_EQ_U64(test, sink.lengths[0], sizeof answered + 28u);
    CHECK_EQ_MEM(test, sink.bytes[0] + sizeof answered, 28, "the catalog is not available", 28);
    run = (direct_call){.kind = POS_REQUEST_CATEGORY_ADD, .payload = &category, .payload_bytes = sizeof category};
    changes_direct_run(&run, &sink);
    CHECK_EQ_U64(test, direct_kind(&sink, 0), POS_ANSWERED_CATEGORIES);
}

static void t_a_result_without_the_menu_answers_nothing(ctest_t *test) {
    pos_change_done done = {.change = 1, .rev = 1, .pos_id = 5};
    direct_call run = {.kind = POS_CHANGE_DONE, .payload = &done, .payload_bytes = sizeof done, .menu = NULL};
    changes_direct_run(&run, &sink);
    CHECK_EQ_U64(test, sink.commits, 0);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

CTEST_SUITE("changes_answer",
            {"an_accepted_add_answers_changed_with_the_new_key", t_an_accepted_add_answers_changed_with_the_new_key},
            {"a_refused_add_answers_refused_with_the_reason", t_a_refused_add_answers_refused_with_the_reason},
            {"a_refused_add_echoes_the_tax_group_and_the_unit", t_a_refused_add_echoes_the_tax_group_and_the_unit},
            {"an_update_answers_changed_and_names_the_product", t_an_update_answers_changed_and_names_the_product},
            {"an_update_equal_to_the_view_answers_unchanged", t_an_update_equal_to_the_view_answers_unchanged},
            {"a_refused_update_answers_the_product_and_the_category", t_a_refused_update_answers_the_product_and_the_category},
            {"retiring_a_failed_add_answers_dropped", t_retiring_a_failed_add_answers_dropped},
            {"a_category_add_answers_changed_with_the_local_ref", t_a_category_add_answers_changed_with_the_local_ref},
            {"a_refused_category_add_answers_the_clashing_category", t_a_refused_category_add_answers_the_clashing_category},
            {"a_category_change_answers_changed_unchanged_and_refused",
             t_a_category_change_answers_changed_unchanged_and_refused},
            {"a_discard_answers_dropped_or_refused_with_the_category", t_a_discard_answers_dropped_or_refused_with_the_category},
            {"every_request_ends_in_one_answer_that_copies_the_call", t_every_request_ends_in_one_answer_that_copies_the_call},
            {"a_call_outside_its_ranges_is_dropped_with_no_answer", t_a_call_outside_its_ranges_is_dropped_with_no_answer},
            {"a_call_with_a_bad_address_or_size_is_dropped", t_a_call_with_a_bad_address_or_size_is_dropped},
            {"a_request_without_the_menu_answers_broken", t_a_request_without_the_menu_answers_broken},
            {"a_result_without_the_menu_answers_nothing", t_a_result_without_the_menu_answers_nothing})
