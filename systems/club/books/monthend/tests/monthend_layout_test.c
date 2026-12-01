#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthend/tests/mefx.h"

static void t_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(monthend_mark_t), 72);
    CHECK_EQ_U64(test, offsetof(monthend_mark_t, item), 4);
    CHECK_EQ_U64(test, offsetof(monthend_mark_t, action), 5);
    CHECK_EQ_U64(test, offsetof(monthend_mark_t, subject), 6);
    CHECK_EQ_U64(test, offsetof(monthend_mark_t, report), 7);
    CHECK_EQ_U64(test, offsetof(monthend_mark_t, person), 8);
    CHECK_EQ_U64(test, offsetof(monthend_mark_t, decided_utc), 16);
    CHECK_EQ_U64(test, offsetof(monthend_mark_t, note), 24);
    CHECK_EQ_U64(test, sizeof(monthend_figures_t), 56);
    CHECK_EQ_U64(test, offsetof(monthend_figures_t, shift_pay_cents), 48);
    CHECK_EQ_U64(test, sizeof(monthend_close_t), 72);
    CHECK_EQ_U64(test, offsetof(monthend_close_t, figures), 16);
    CHECK_EQ_U64(test, sizeof(monthend_reopen_t), 72);
    CHECK_EQ_U64(test, offsetof(monthend_reopen_t, note), 16);
    CHECK_EQ_U64(test, sizeof(monthend_class_t), 24);
    CHECK_EQ_U64(test, offsetof(monthend_class_t, class), 13);
    CHECK_EQ_U64(test, offsetof(monthend_class_t, person), 16);
    CHECK_EQ_U64(test, sizeof(monthend_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(monthend_rejected_t, command), 4);
    CHECK_EQ_U64(test, offsetof(monthend_rejected_t, reason), 6);
    CHECK_EQ_U64(test, offsetof(monthend_rejected_t, item), 7);
}

static void t_the_slice_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(monthend_month_t), 96);
    CHECK_EQ_U64(test, offsetof(monthend_month_t, figures), 32);
    CHECK_EQ_U64(test, offsetof(monthend_slice_t, marks), 23040);
    CHECK_EQ_U64(test, offsetof(monthend_slice_t, classes), 170496);
    CHECK_EQ_U64(test, offsetof(monthend_slice_t, n_months), 182784);
    CHECK_EQ_U64(test, offsetof(monthend_slice_t, n_rejected), 182796);
    CHECK_EQ_U64(test, sizeof(monthend_slice_t), 182800);
    CHECK_EQ_U64(test, MONTHEND_SLICE, 59);
}

static void t_type_ids_follow_the_contract_table(ctest_t *test) {
    CHECK_EQ_U64(test, MONTHEND_MARK, 0x1030);
    CHECK_EQ_U64(test, MONTHEND_CLOSE, 0x1031);
    CHECK_EQ_U64(test, MONTHEND_REOPEN, 0x1032);
    CHECK_EQ_U64(test, MONTHEND_PUT_CLASS, 0x1033);
    CHECK_EQ_U64(test, MONTHEND_MARKED, 0x1070);
    CHECK_EQ_U64(test, MONTHEND_CLOSED, 0x1071);
    CHECK_EQ_U64(test, MONTHEND_REOPENED, 0x1072);
    CHECK_EQ_U64(test, MONTHEND_CLASS_SET, 0x1073);
    CHECK_EQ_U64(test, MONTHEND_REJECTED, 0x1074);
}

static void t_the_type_table_passes_the_event_check(ctest_t *test) {
    size_t row;
    CHECK(test, ev_table_check(monthend_types, monthend_n_types));
    CHECK_EQ_U64(test, monthend_n_types, 9);
    for (row = 0; row < monthend_n_types; row++) {
        uint16_t kind = (uint16_t)(monthend_types[row].id & 0xC0u);
        CHECK_EQ_U64(test, monthend_types[row].cls, kind == CLUB_FACTS_AT ? EV_DURABLE : EV_EPHEMERAL);
        CHECK_EQ_U64(test, monthend_types[row].ver, MONTHEND_TYPE_VERSION);
    }
}

static void t_the_module_folds_its_slice_and_reacts_to_its_four_commands(ctest_t *test) {
    const club_reactor_t *reactor = &monthend_module.reactors[0];
    CHECK(test, strcmp(monthend_module.name, "monthend") == 0);
    CHECK_EQ_U64(test, monthend_module.n_folds, 1);
    CHECK_EQ_U64(test, monthend_module.folds[0].slice, MONTHEND_SLICE);
    CHECK_EQ_U64(test, monthend_module.folds[0].bytes, sizeof(monthend_slice_t));
    CHECK_EQ_U64(test, monthend_module.folds[0].n_in, 5);
    CHECK_EQ_U64(test, monthend_module.n_reactors, 1);
    CHECK_EQ_U64(test, reactor->n_in, 4);
    CHECK_EQ_U64(test, reactor->n_reads, 1);
    CHECK_EQ_U64(test, reactor->reads[0], MONTHEND_SLICE);
    CHECK_EQ_U64(test, reactor->n_emits, 5);
    CHECK_EQ_U64(test, reactor->max_emit, MONTHEND_MAX_EMIT);
    CHECK_EQ_U64(test, reactor->rank, CLUB_RANK_DOMAIN);
}

CTEST_SUITE("monthend_layout",
    {"payloads_are_pinned", t_payloads_are_pinned},
    {"the_slice_is_pinned", t_the_slice_is_pinned},
    {"type_ids_follow_the_contract_table", t_type_ids_follow_the_contract_table},
    {"the_type_table_passes_the_event_check", t_the_type_table_passes_the_event_check},
    {"the_module_folds_its_slice_and_reacts_to_its_four_commands",
     t_the_module_folds_its_slice_and_reacts_to_its_four_commands})
