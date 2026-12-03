#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t place = 0; place < alerts_module.handler_count; place++) {
        if (alerts_module.handlers[place].kind == kind) return &alerts_module.handlers[place];
    }
    return NULL;
}

static bool emits(const ev_handler *handler, uint16_t kind) {
    for (uint32_t place = 0; handler != NULL && place < handler->emit_count; place++) {
        if (handler->emits[place].kind == kind && handler->emits[place].most == 1u) return true;
    }
    return false;
}

static void t_the_record_has_the_contract_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(alerts_record), 96);
    CHECK_EQ_U64(test, offsetof(alerts_record, done_utc), 8);
    CHECK_EQ_U64(test, offsetof(alerts_record, amount_cents), 16);
    CHECK_EQ_U64(test, offsetof(alerts_record, subject), 24);
    CHECK_EQ_U64(test, offsetof(alerts_record, title), 40);
    CHECK_EQ_U64(test, offsetof(alerts_record, night), 72);
    CHECK_EQ_U64(test, offsetof(alerts_record, done_by), 76);
    CHECK_EQ_U64(test, offsetof(alerts_record, note_at), 80);
    CHECK_EQ_U64(test, offsetof(alerts_record, kind), 84);
    CHECK_EQ_U64(test, offsetof(alerts_record, state), 86);
    CHECK_EQ_U64(test, offsetof(alerts_record, title_bytes), 87);
    CHECK_EQ_U64(test, offsetof(alerts_record, note_bytes), 88);
}

static void t_the_list_and_the_filter_have_the_contract_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(alerts_list), 335896);
    CHECK_EQ_U64(test, offsetof(alerts_list, index), 196608);
    CHECK_EQ_U64(test, offsetof(alerts_list, pool), 204800);
    CHECK_EQ_U64(test, offsetof(alerts_list, n_records), 335872);
    CHECK_EQ_U64(test, offsetof(alerts_list, n_open), 335876);
    CHECK_EQ_U64(test, offsetof(alerts_list, n_rejected), 335880);
    CHECK_EQ_U64(test, offsetof(alerts_list, n_refused), 335884);
    CHECK_EQ_U64(test, offsetof(alerts_list, n_ignored), 335888);
    CHECK_EQ_U64(test, offsetof(alerts_list, note_used), 335892);
    CHECK_EQ_U64(test, sizeof(alerts_state), sizeof(alerts_list));
    CHECK_EQ_U64(test, sizeof(alerts_filter), 12);
    CHECK_EQ_U64(test, offsetof(alerts_filter, to_day), 4);
    CHECK_EQ_U64(test, offsetof(alerts_filter, show), 8);
}

static void t_the_descriptor_names_what_it_handles_reads_and_folds(ctest_t *test) {
    CHECK_EQ_STR(test, alerts_module.name, "notify.alerts");
    CHECK_EQ_U64(test, alerts_module.handler_count, 2);
    CHECK(test, handler_of(NOTIFY_RAISE) != NULL);
    CHECK(test, handler_of(NOTIFY_MARK_DONE) != NULL);
    CHECK_EQ_U64(test, alerts_module.read_count, 1);
    CHECK_EQ_STR(test, alerts_module.reads[0].selector, "notify.list");
    CHECK_EQ_U64(test, alerts_module.reads[0].bytes, ALERTS_LIST_BYTES);
    CHECK_EQ_U64(test, alerts_module.selector_count, 1);
    CHECK_EQ_STR(test, alerts_module.selectors[0].name, "notify.list");
    CHECK_EQ_U64(test, alerts_module.selectors[0].fold_count, 4);
    CHECK_EQ_U64(test, alerts_module.state_bytes, sizeof(alerts_state));
}

static void t_a_raise_emits_one_answer_and_a_mark_done_one_answered(ctest_t *test) {
    CHECK(test, emits(handler_of(NOTIFY_RAISE), NOTIFY_OPENED));
    CHECK(test, emits(handler_of(NOTIFY_RAISE), NOTIFY_REJECTED));
    CHECK_EQ_U64(test, handler_of(NOTIFY_RAISE)->emit_count, 2);
    CHECK(test, emits(handler_of(NOTIFY_MARK_DONE), NOTIFY_DONE));
    CHECK(test, emits(handler_of(NOTIFY_MARK_DONE), NOTIFY_REFUSED));
    CHECK(test, emits(handler_of(NOTIFY_MARK_DONE), NOTIFY_ANSWERED));
    CHECK_EQ_U64(test, handler_of(NOTIFY_MARK_DONE)->emit_count, 3);
}

static void t_the_module_opens_on_the_bench_alone(ctest_t *test) {
    CHECK(test, alerts_bench_open());
    CHECK(test, alerts_bench_list() != NULL);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 0);
    CHECK_EQ_U64(test, alerts_free(alerts_bench_list()), NOTIFY_CAP);
}

static void t_the_state_is_the_list_alone_with_no_scratch(ctest_t *test) {
    CHECK_EQ_U64(test, alerts_module.scratch_bytes, 0);
    CHECK_EQ_U64(test, alerts_module.slot_count, 0);
    CHECK_EQ_U64(test, alerts_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, alerts_module.selectors[0].bytes, sizeof(alerts_list));
}

CTEST_SUITE("alerts_module",
            {"the_record_has_the_contract_layout", t_the_record_has_the_contract_layout},
            {"the_list_and_the_filter_have_the_contract_sizes", t_the_list_and_the_filter_have_the_contract_sizes},
            {"the_descriptor_names_what_it_handles_reads_and_folds",
             t_the_descriptor_names_what_it_handles_reads_and_folds},
            {"a_raise_emits_one_answer_and_a_mark_done_one_answered",
             t_a_raise_emits_one_answer_and_a_mark_done_one_answered},
            {"the_module_opens_on_the_bench_alone", t_the_module_opens_on_the_bench_alone},
            {"the_state_is_the_list_alone_with_no_scratch", t_the_state_is_the_list_alone_with_no_scratch})
