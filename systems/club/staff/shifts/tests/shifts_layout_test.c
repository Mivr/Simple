#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static void t_command_payloads_have_their_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(shifts_position_t), 32);
    CHECK_EQ_U64(t, offsetof(shifts_position_t, pay_cents), 4);
    CHECK_EQ_U64(t, offsetof(shifts_position_t, name), 8);
    CHECK_EQ_U64(t, sizeof(shifts_line_t), 6);
    CHECK_EQ_U64(t, offsetof(shifts_line_t, count), 1);
    CHECK_EQ_U64(t, offsetof(shifts_line_t, start_offset), 2);
    CHECK_EQ_U64(t, offsetof(shifts_line_t, end_offset), 4);
    CHECK_EQ_U64(t, sizeof(shifts_stage_t), 72);
    CHECK_EQ_U64(t, offsetof(shifts_stage_t, first), 16);
    CHECK_EQ_U64(t, offsetof(shifts_stage_t, n), 17);
    CHECK_EQ_U64(t, offsetof(shifts_stage_t, total), 18);
    CHECK_EQ_U64(t, offsetof(shifts_stage_t, line), 20);
    CHECK_EQ_U64(t, offsetof(shifts_stage_t, reserved2), 68);
    CHECK_EQ_U64(t, sizeof(shifts_commit_t), 32);
    CHECK_EQ_U64(t, offsetof(shifts_commit_t, since_utc), 16);
    CHECK_EQ_U64(t, offsetof(shifts_commit_t, total), 24);
}

static void t_shift_command_payloads_have_their_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(shifts_put_t), 32);
    CHECK_EQ_U64(t, offsetof(shifts_put_t, position), 16);
    CHECK_EQ_U64(t, offsetof(shifts_put_t, slot), 17);
    CHECK_EQ_U64(t, offsetof(shifts_put_t, fix), 18);
    CHECK_EQ_U64(t, offsetof(shifts_put_t, person), 20);
    CHECK_EQ_U64(t, offsetof(shifts_put_t, start_offset), 24);
    CHECK_EQ_U64(t, offsetof(shifts_put_t, end_offset), 26);
    CHECK_EQ_U64(t, offsetof(shifts_put_t, pay_cents), 28);
    CHECK_EQ_U64(t, sizeof(shifts_key_t), 20);
    CHECK_EQ_U64(t, offsetof(shifts_key_t, position), 16);
    CHECK_EQ_U64(t, offsetof(shifts_key_t, slot), 17);
}

static void t_fact_payloads_have_their_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(shifts_row_t), 16);
    CHECK_EQ_U64(t, offsetof(shifts_row_t, flags), 2);
    CHECK_EQ_U64(t, offsetof(shifts_row_t, person), 4);
    CHECK_EQ_U64(t, offsetof(shifts_row_t, start_offset), 8);
    CHECK_EQ_U64(t, offsetof(shifts_row_t, end_offset), 10);
    CHECK_EQ_U64(t, offsetof(shifts_row_t, pay_cents), 12);
    CHECK_EQ_U64(t, sizeof(shifts_row_set_t), 32);
    CHECK_EQ_U64(t, offsetof(shifts_row_set_t, row), 16);
    CHECK_EQ_U64(t, sizeof(shifts_note_t), 72);
    CHECK_EQ_U64(t, offsetof(shifts_note_t, text), 20);
    CHECK_EQ_U64(t, sizeof(shifts_frozen_t), 48);
    CHECK_EQ_U64(t, offsetof(shifts_frozen_t, series), 16);
    CHECK_EQ_U64(t, offsetof(shifts_frozen_t, start_utc), 32);
    CHECK_EQ_U64(t, offsetof(shifts_frozen_t, end_utc), 40);
    CHECK_EQ_U64(t, sizeof(shifts_rejected_t), 28);
    CHECK_EQ_U64(t, offsetof(shifts_rejected_t, command), 16);
    CHECK_EQ_U64(t, offsetof(shifts_rejected_t, reason), 18);
    CHECK_EQ_U64(t, offsetof(shifts_rejected_t, position), 19);
    CHECK_EQ_U64(t, offsetof(shifts_rejected_t, slot), 20);
    CHECK_EQ_U64(t, offsetof(shifts_rejected_t, person), 24);
}

static void t_slice_parts_add_up_to_253048_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(shifts_series_t), 104);
    CHECK_EQ_U64(t, sizeof(shifts_staging_t), 96);
    CHECK_EQ_U64(t, sizeof(shifts_entry_t), 296);
    CHECK_EQ_U64(t, offsetof(shifts_slice_t, position), 0);
    CHECK_EQ_U64(t, offsetof(shifts_slice_t, series), 1024);
    CHECK_EQ_U64(t, offsetof(shifts_slice_t, staging), 7680);
    CHECK_EQ_U64(t, offsetof(shifts_slice_t, event), 7776);
    CHECK_EQ_U64(t, offsetof(shifts_slice_t, note), 216160);
    CHECK_EQ_U64(t, offsetof(shifts_slice_t, n_events), 253024);
    CHECK_EQ_U64(t, sizeof(shifts_slice_t), 253048);
    CHECK(t, sizeof(shifts_slice_t) <= SHIFTS_SLICE_BUDGET_BYTES);
}

static unsigned rows_of_class(uint8_t cls) {
    unsigned n = 0, i;
    for (i = 0; i < shifts_n_types; i++) n += shifts_types[i].cls == cls ? 1u : 0u;
    return n;
}

static void t_type_table_has_8_commands_and_8_facts_and_checks(ctest_t *t) {
    unsigned i;
    CHECK(t, ev_table_check(shifts_types, shifts_n_types));
    CHECK_EQ_U64(t, shifts_n_types, 16);
    CHECK_EQ_U64(t, rows_of_class(EV_EPHEMERAL), 8);
    CHECK_EQ_U64(t, rows_of_class(EV_DURABLE), 8);
    for (i = 0; i < shifts_n_types; i++) {
        CHECK_EQ_U64(t, shifts_types[i].ver, 1);
        CHECK_EQ_U64(t, shifts_types[i].rank, 0);
        CHECK_EQ_U64(t, shifts_types[i].cls == EV_DURABLE, shifts_types[i].id >= CLUB_BASE_STAFF + CLUB_FACTS_AT);
    }
    CHECK_EQ_U64(t, shifts_types[0].id, 0x0600);
    CHECK_EQ_U64(t, shifts_types[15].id, 0x0647);
    CHECK_EQ_STR(t, shifts_types[14].name, "shifts.event_frozen");
}

static void t_module_exports_one_fold_and_two_reactors(ctest_t *t) {
    const club_reactor_t *cmd = &shifts_module.reactors[0], *freeze = &shifts_module.reactors[1];
    CHECK_EQ_STR(t, shifts_module.name, "shifts");
    CHECK(t, shifts_module.types == shifts_types);
    CHECK_EQ_U64(t, shifts_module.n_folds, 1);
    CHECK_EQ_U64(t, shifts_module.folds[0].slice, SHIFTS_SLICE);
    CHECK_EQ_U64(t, shifts_module.folds[0].bytes, sizeof(shifts_slice_t));
    CHECK_EQ_U64(t, shifts_module.folds[0].n_in, 8);
    CHECK_EQ_U64(t, shifts_module.n_reactors, 2);
    CHECK(t, cmd->fn == shifts_react && freeze->fn == shifts_freeze_react);
    CHECK_EQ_U64(t, cmd->n_in, 8);
    CHECK_EQ_U64(t, cmd->max_emit, 2);
    CHECK_EQ_U64(t, cmd->n_reads, 3);
    CHECK_EQ_U64(t, cmd->reads[0], CLUB_SLICE_STAFF);
    CHECK_EQ_U64(t, cmd->reads[1], CLUB_SLICE_CALENDAR);
    CHECK_EQ_U64(t, cmd->reads[2], CLUB_SLICE_PEOPLE);
    CHECK_EQ_U64(t, freeze->in[0], CLUB_TICK);
    CHECK_EQ_U64(t, freeze->max_emit, SHIFTS_FREEZE_PER_TICK);
    CHECK_EQ_U64(t, SHIFTS_FREEZE_PER_TICK, 2);
    CHECK_EQ_U64(t, freeze->emits[0], SHIFTS_EVENT_FROZEN);
    CHECK_EQ_U64(t, freeze->rank, CLUB_RANK_DOMAIN);
}

static void t_wiring_of_cal_people_shifts_has_depth_2_and_fanout_8(ctest_t *t) {
    rx_wiring_t w = sfx_wiring();
    rxwire_report_t rep;
    CHECK_EQ_U64(t, w.n_types, club_root_n_types + cal_n_types + 9 + shifts_n_types);
    CHECK_EQ_U64(t, w.n_folds, 3);
    CHECK_EQ_U64(t, w.n_reactors, 4);
    CHECK_EQ_I64(t, rxwire_validate(&w, &rep), RXW_OK);
    CHECK_EQ_U64(t, rep.depth, 2);
    CHECK_EQ_U64(t, rep.fanout, 8);
}

CTEST_SUITE("shifts_layout",
    {"command_payloads_have_their_pinned_layout", t_command_payloads_have_their_pinned_layout},
    {"shift_command_payloads_have_their_pinned_layout", t_shift_command_payloads_have_their_pinned_layout},
    {"fact_payloads_have_their_pinned_layout", t_fact_payloads_have_their_pinned_layout},
    {"slice_parts_add_up_to_253048_bytes", t_slice_parts_add_up_to_253048_bytes},
    {"type_table_has_8_commands_and_8_facts_and_checks", t_type_table_has_8_commands_and_8_facts_and_checks},
    {"module_exports_one_fold_and_two_reactors", t_module_exports_one_fold_and_two_reactors},
    {"wiring_of_cal_people_shifts_has_depth_2_and_fanout_8",
     t_wiring_of_cal_people_shifts_has_depth_2_and_fanout_8})
