#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"
#include "lib/rt/evtest/tests/fixture.h"

enum { WIDE_SIZE = 300, INPUT_CAP = EV_MAX_INPUTS };

static evtest_kit kit;
static evwire_report report;
static _Alignas(8) unsigned char spare_journal[64];
static ev_kind_ref wide_inputs[INPUT_CAP + 1];

static evtest_rc open_with(const evtest_kit_config *extra) {
    evtest_config config = chain_config("chain.left", CHAIN_ALL);
    return evtest_kit_open(&kit, &config, extra, &report);
}

static evtest_rc open_with_inputs(const ev_kind_ref *inputs, uint16_t count) {
    evtest_kit_config extra = chain_extra();
    extra.inputs = inputs;
    extra.input_count = count;
    return open_with(&extra);
}

static void t_kit_open_makes_a_kit_with_an_empty_journal(ctest_t *test) {
    evtest_kit_config extra = chain_extra();
    evtest_refusal_info refusal;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_OK);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK(test, !evtest_kit_spoiled(&kit));
    CHECK(test, kit.extra.journal == extra.journal);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
    refusal = evtest_kit_refusal(&kit);
    CHECK_EQ_I64(test, refusal.reason, EV_REFUSED_NONE);
    CHECK_EQ_U64(test, refusal.instance, EV_NO_INSTANCE);
    CHECK_EQ_U64(test, refusal.kind, EV_NO_KIND);
    CHECK_EQ_U64(test, refusal.emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, refusal.at_seq, 0);
    CHECK(test, refusal.module == NULL);
}

static void t_kit_open_declares_the_inputs_and_the_step_budget(ctest_t *test) {
    const evplan_kind *row;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_U64(test, kit.bench.system.input_count, chain_input_count);
    CHECK_EQ_U64(test, evplan_step_bytes(&kit.bench.plan, 0), CHAIN_STEP_BYTES);
    row = evplan_kind_of(&kit.bench.plan, 0, CHAIN_GO);
    CHECK(test, row != NULL && (row->flags & EVPLAN_INPUT) != 0);
    row = evplan_kind_of(&kit.bench.plan, 0, CHAIN_HOP1);
    CHECK(test, row != NULL && (row->flags & EVPLAN_INPUT) == 0);
}

static void t_a_step_budget_of_zero_is_the_whole_area(ctest_t *test) {
    evtest_kit_config extra = chain_extra();
    extra.step_bytes = 0;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_OK);
    CHECK_EQ_U64(test, evplan_step_bytes(&kit.bench.plan, 0), CHAIN_AREA_BYTES);
}

static void t_kit_open_needs_a_kit_and_extras(ctest_t *test) {
    evtest_config config = chain_config("chain.left", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    report.finding = EVWIRE_CYCLE;
    CHECK_EQ_I64(test, evtest_kit_open(NULL, &config, &extra, &report), EVTEST_ARG);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, NULL, &report), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_open(&kit, NULL, &extra, &report), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, NULL), EVTEST_OK);
}

static void t_a_journal_not_8_aligned_is_an_argument_error(ctest_t *test) {
    evtest_kit_config extra = chain_extra();
    extra.journal = spare_journal + 4;
    extra.journal_bytes = 32;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_ARG);
    extra.journal = spare_journal + 8;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_OK);
}

static void t_journal_bytes_without_a_journal_is_an_argument_error(ctest_t *test) {
    evtest_kit_config extra = chain_extra();
    extra.journal = NULL;
    extra.journal_bytes = 8;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_ARG);
    extra.journal_bytes = 0;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_OK);
    extra.journal = spare_journal;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_OK);
}

static void t_the_bench_argument_rules_hold_for_a_kit(ctest_t *test) {
    evtest_config config = chain_config("chain.left", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    config.system_name = NULL;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, &report), EVTEST_ARG);
    config = chain_config("chain.missing", CHAIN_ALL);
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, &report), EVTEST_ARG);
    config = chain_config("chain.left", CHAIN_ALL);
    config.scratch_bytes = 0;
    config.scratch = NULL;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, &report), EVTEST_OK);
}

static void t_an_input_without_an_entry_is_a_wiring_failure(ctest_t *test) {
    static const ev_kind_ref inputs[] = {{.kind = CHAIN_SEEN + 10, .entry = &chain_go_entry}};
    CHECK_EQ_I64(test, open_with_inputs(inputs, 1), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_UNKNOWN_KIND);
    CHECK_EQ_U64(test, report.kind, CHAIN_SEEN + 10);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_ARG);
}

static void t_an_input_with_another_entry_is_a_wiring_failure(ctest_t *test) {
    static const ev_kind_ref inputs[] = {{.kind = CHAIN_GO, .entry = &chain_hop1_entry}};
    CHECK_EQ_I64(test, open_with_inputs(inputs, 1), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_ENTRY_MISMATCH);
}

static void t_an_input_of_a_runtime_kind_is_a_wiring_failure(ctest_t *test) {
    static const ev_kind_ref inputs[] = {{.kind = EV_KIND_STARTED, .entry = &ev_rt_started_entry}};
    CHECK_EQ_I64(test, open_with_inputs(inputs, 1), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_RUNTIME_KIND);
}

static void t_an_input_list_missing_for_its_count_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, open_with_inputs(NULL, 2), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_ARG);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_ARG);
}

static void t_kit_open_passes_memory_and_wiring_through(ctest_t *test) {
    fixture_wide_shape shape = {.entries = EVTEST_MAX_KINDS, .extra_fold = false};
    evtest_config config = fixture_config("counts.loop");
    evtest_kit_config extra = chain_extra();
    extra.inputs = NULL;
    extra.input_count = 0;
    config.subsystem = &fixture_loop_subsystem;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, &report), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_CYCLE);
    config = fixture_config("wide.idle");
    config.subsystem = fixture_wide(&shape);
    config.foreign = NULL;
    config.shared_count = 0;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, &report), EVTEST_MEMORY);
}

static evtest_rc open_wide_with_inputs(uint16_t count) {
    fixture_wide_shape shape = {.entries = WIDE_SIZE, .extra_fold = false};
    evtest_config config = fixture_config("wide.idle");
    evtest_kit_config extra = chain_extra();
    const ev_catalog *catalog;
    config.subsystem = fixture_wide(&shape);
    config.foreign = NULL;
    config.shared_count = 0;
    catalog = fixture_wide_catalog();
    for (uint16_t index = 0; index < count; index++) {
        wide_inputs[index] = (ev_kind_ref){.kind = (uint16_t)(EV_SCOPE_KINDS + index), .entry = catalog->entries[index]};
    }
    extra.inputs = wide_inputs;
    extra.input_count = count;
    return evtest_kit_open(&kit, &config, &extra, &report);
}

static void t_inputs_up_to_the_declaration_cap_open(ctest_t *test) {
    CHECK_EQ_I64(test, open_wide_with_inputs(INPUT_CAP), EVTEST_OK);
    CHECK_EQ_U64(test, kit.bench.system.input_count, INPUT_CAP);
}

static void t_one_input_past_the_declaration_cap_is_a_wiring_failure(ctest_t *test) {
    CHECK_EQ_I64(test, open_wide_with_inputs(INPUT_CAP + 1), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_TOO_MANY);
}

static void t_a_failed_kit_open_leaves_the_kit_unusable(ctest_t *test) {
    evtest_kit_config extra = chain_extra();
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_OK);
    extra.journal = spare_journal + 4;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 0);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_NONE);
}

static void t_kit_open_makes_a_spoiled_kit_usable_again(ctest_t *test) {
    evtest_kit_config extra = chain_extra();
    extra.journal = NULL;
    extra.journal_bytes = 0;
    CHECK_EQ_I64(test, open_with(&extra), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK(test, evtest_kit_spoiled(&kit));
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK(test, !evtest_kit_spoiled(&kit));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
}

static void t_accessors_of_a_missing_or_closed_kit(ctest_t *test) {
    static evtest_kit closed;
    CHECK(test, !evtest_kit_spoiled(NULL));
    CHECK(test, !evtest_kit_spoiled(&closed));
    CHECK_EQ_I64(test, evtest_kit_refusal(NULL).reason, EV_REFUSED_NONE);
    CHECK_EQ_U64(test, evtest_kit_refusal(&closed).instance, EV_NO_INSTANCE);
    CHECK_EQ_I64(test, chain_fold_hop(&closed, CHAIN_HOP1, 1, 1), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&closed), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(NULL), EVTEST_ARG);
}

static void t_the_kit_wraps_the_bench_in_a_few_bytes(ctest_t *test) {
    CHECK(test, sizeof(evtest_kit) < 65536);
    CHECK(test, sizeof(evtest_kit) - sizeof(evtest) <= 128);
}

CTEST_SUITE("kit_open",
            {"kit_open_makes_a_kit_with_an_empty_journal", t_kit_open_makes_a_kit_with_an_empty_journal},
            {"kit_open_declares_the_inputs_and_the_step_budget", t_kit_open_declares_the_inputs_and_the_step_budget},
            {"a_step_budget_of_zero_is_the_whole_area", t_a_step_budget_of_zero_is_the_whole_area},
            {"kit_open_needs_a_kit_and_extras", t_kit_open_needs_a_kit_and_extras},
            {"a_journal_not_8_aligned_is_an_argument_error", t_a_journal_not_8_aligned_is_an_argument_error},
            {"journal_bytes_without_a_journal_is_an_argument_error",
             t_journal_bytes_without_a_journal_is_an_argument_error},
            {"the_bench_argument_rules_hold_for_a_kit", t_the_bench_argument_rules_hold_for_a_kit},
            {"an_input_without_an_entry_is_a_wiring_failure", t_an_input_without_an_entry_is_a_wiring_failure},
            {"an_input_with_another_entry_is_a_wiring_failure", t_an_input_with_another_entry_is_a_wiring_failure},
            {"an_input_of_a_runtime_kind_is_a_wiring_failure", t_an_input_of_a_runtime_kind_is_a_wiring_failure},
            {"an_input_list_missing_for_its_count_is_refused", t_an_input_list_missing_for_its_count_is_refused},
            {"kit_open_passes_memory_and_wiring_through", t_kit_open_passes_memory_and_wiring_through},
            {"inputs_up_to_the_declaration_cap_open", t_inputs_up_to_the_declaration_cap_open},
            {"one_input_past_the_declaration_cap_is_a_wiring_failure",
             t_one_input_past_the_declaration_cap_is_a_wiring_failure},
            {"a_failed_kit_open_leaves_the_kit_unusable", t_a_failed_kit_open_leaves_the_kit_unusable},
            {"kit_open_makes_a_spoiled_kit_usable_again", t_kit_open_makes_a_spoiled_kit_usable_again},
            {"accessors_of_a_missing_or_closed_kit", t_accessors_of_a_missing_or_closed_kit},
            {"the_kit_wraps_the_bench_in_a_few_bytes", t_the_kit_wraps_the_bench_in_a_few_bytes})
