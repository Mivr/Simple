#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

static void t_core_payload_is_72_bytes_without_padding(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(resv_core_t), 72);
    CHECK_EQ_U64(t, offsetof(resv_core_t, event), 16);
    CHECK_EQ_U64(t, offsetof(resv_core_t, table), 32);
    CHECK_EQ_U64(t, offsetof(resv_core_t, created_utc), 48);
    CHECK_EQ_U64(t, offsetof(resv_core_t, updated_utc), 56);
    CHECK_EQ_U64(t, offsetof(resv_core_t, arrival_min), 64);
    CHECK_EQ_U64(t, offsetof(resv_core_t, party), 66);
    CHECK_EQ_U64(t, offsetof(resv_core_t, status), 67);
    CHECK_EQ_U64(t, offsetof(resv_core_t, lang), 68);
    CHECK_EQ_U64(t, offsetof(resv_core_t, texts), 70);
    CHECK_EQ_U64(t, offsetof(resv_core_t, reserved), 71);
}

static void t_small_payloads_have_their_pinned_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(resv_cancelled_t), 24);
    CHECK_EQ_U64(t, offsetof(resv_cancelled_t, cancelled_utc), 16);
    CHECK_EQ_U64(t, sizeof(resv_id_t), 16);
    CHECK_EQ_U64(t, sizeof(resv_outside_t), 32);
    CHECK_EQ_U64(t, offsetof(resv_outside_t, updated_utc), 16);
    CHECK_EQ_U64(t, offsetof(resv_outside_t, fields), 24);
    CHECK_EQ_U64(t, sizeof(resv_change_id_t), 8);
    CHECK_EQ_U64(t, sizeof(resv_rejected_t), 24);
    CHECK_EQ_U64(t, offsetof(resv_rejected_t, change), 16);
    CHECK_EQ_U64(t, offsetof(resv_rejected_t, command), 20);
    CHECK_EQ_U64(t, offsetof(resv_rejected_t, reason), 22);
    CHECK_EQ_U64(t, offsetof(resv_rejected_t, field), 23);
}

static void t_request_and_outcome_payloads_are_72_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(resv_request_t), 72);
    CHECK_EQ_U64(t, offsetof(resv_request_t, event), 16);
    CHECK_EQ_U64(t, offsetof(resv_request_t, table), 32);
    CHECK_EQ_U64(t, offsetof(resv_request_t, at_utc), 48);
    CHECK_EQ_U64(t, offsetof(resv_request_t, person), 56);
    CHECK_EQ_U64(t, offsetof(resv_request_t, change), 60);
    CHECK_EQ_U64(t, offsetof(resv_request_t, arrival_min), 64);
    CHECK_EQ_U64(t, offsetof(resv_request_t, kind), 66);
    CHECK_EQ_U64(t, offsetof(resv_request_t, fields), 67);
    CHECK_EQ_U64(t, offsetof(resv_request_t, party), 68);
    CHECK_EQ_U64(t, offsetof(resv_request_t, texts), 69);
    CHECK_EQ_U64(t, offsetof(resv_request_t, lang), 70);
    CHECK_EQ_U64(t, sizeof(resv_outcome_t), 72);
    CHECK_EQ_U64(t, offsetof(resv_outcome_t, kind), 4);
    CHECK_EQ_U64(t, offsetof(resv_outcome_t, fields), 5);
    CHECK_EQ_U64(t, offsetof(resv_outcome_t, texts), 6);
    CHECK_EQ_U64(t, offsetof(resv_outcome_t, applies), 7);
    CHECK_EQ_U64(t, offsetof(resv_outcome_t, resv), 8);
    CHECK_EQ_U64(t, offsetof(resv_outcome_t, reason), 24);
}

static void t_record_change_view_and_slices_have_their_pinned_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(resv_record_t), 96);
    CHECK_EQ_U64(t, offsetof(resv_record_t, flags), 89);
    CHECK_EQ_U64(t, sizeof(resv_change_t), 128);
    CHECK_EQ_U64(t, offsetof(resv_change_t, state), 120);
    CHECK_EQ_U64(t, sizeof(resv_view_t), 96);
    CHECK_EQ_U64(t, offsetof(resv_view_t, mark), 92);
    CHECK_EQ_U64(t, sizeof(resv_counts_t), 16);
    CHECK_EQ_U64(t, sizeof(resv_slice_t), 229392);
    CHECK_EQ_U64(t, sizeof(resv_stage_t), 1048);
    CHECK_EQ_U64(t, sizeof(resv_texts_t), 230440);
    CHECK_EQ_U64(t, offsetof(resv_texts_t, pool), 1064);
}

static void t_type_table_passes_the_check_and_keeps_ids_in_range(ctest_t *t) {
    size_t i, commands = 0, facts = 0;
    CHECK(t, ev_table_check(resv_types, resv_n_types));
    CHECK_EQ_U64(t, resv_n_types, 19);
    for (i = 0; i < resv_n_types; i++) {
        uint16_t id = resv_types[i].id;
        bool command = id >= CLUB_BASE_RESERVATIONS && id < CLUB_BASE_RESERVATIONS + CLUB_FACTS_AT;
        bool fact = id >= CLUB_BASE_RESERVATIONS + CLUB_FACTS_AT && id < CLUB_BASE_RESERVATIONS + CLUB_SIGNALS_AT;
        CHECK(t, command || fact);
        CHECK_EQ_U64(t, resv_types[i].cls, command ? EV_EPHEMERAL : EV_DURABLE);
        CHECK_EQ_U64(t, resv_types[i].ver, 1);
        CHECK_EQ_U64(t, resv_types[i].rank, 0);
        if (command) commands++;
        if (fact) facts++;
    }
    CHECK_EQ_U64(t, commands, 8);
    CHECK_EQ_U64(t, facts, 11);
    CHECK_EQ_U64(t, RESV_REJECTED, 0x044A);
}

static void t_module_exports_two_folds_and_two_reactors(ctest_t *t) {
    CHECK_EQ_STR(t, resv_module.name, "resv");
    CHECK(t, resv_module.types == resv_types);
    CHECK_EQ_U64(t, resv_module.n_folds, 2);
    CHECK_EQ_U64(t, resv_module.folds[0].slice, 12);
    CHECK_EQ_U64(t, resv_module.folds[1].slice, 13);
    CHECK_EQ_U64(t, resv_module.folds[0].bytes, sizeof(resv_slice_t));
    CHECK_EQ_U64(t, resv_module.folds[1].bytes, sizeof(resv_texts_t));
    CHECK_EQ_U64(t, resv_module.n_reactors, 2);
    CHECK_EQ_U64(t, resv_module.reactors[0].max_emit, RESV_MAX_EMIT);
    CHECK_EQ_U64(t, resv_module.reactors[0].n_reads, 3);
    CHECK_EQ_U64(t, resv_module.reactors[0].reads[2], CLUB_SLICE_CALENDAR);
    CHECK_EQ_U64(t, resv_module.reactors[1].max_emit, RESV_TICK_FAILS);
    CHECK_EQ_U64(t, RESV_TICK_FAILS, 2);
    CHECK_EQ_U64(t, resv_module.reactors[1].n_in, 1);
    CHECK_EQ_U64(t, resv_module.reactors[1].in[0], CLUB_TICK);
    CHECK_EQ_U64(t, resv_module.reactors[1].n_reads, 2);
    CHECK_EQ_U64(t, resv_module.reactors[1].rank, CLUB_RANK_DOMAIN);
}

static void t_wiring_with_the_calendar_and_the_tick_validates(ctest_t *t) {
    rx_wiring_t w = rvfx_wiring();
    rxwire_report_t rep;
    CHECK_EQ_U64(t, w.n_types, 19 + 19 + 5);
    CHECK_EQ_U64(t, rxwire_validate(&w, &rep), RXW_OK);
    CHECK_EQ_U64(t, rep.depth, 2);
    CHECK_EQ_U64(t, rep.fanout, 8);
}

static void t_no_reactor_consumes_a_fact(ctest_t *t) {
    uint8_t r, i;
    for (r = 0; r < resv_module.n_reactors; r++) {
        for (i = 0; i < resv_module.reactors[r].n_in; i++) {
            const ev_type_t *row = rvfx_row(resv_module.reactors[r].in[i]);
            CHECK(t, row == NULL || row->cls == EV_EPHEMERAL);
        }
    }
}

CTEST_SUITE("resv_layout",
    {"core_payload_is_72_bytes_without_padding", t_core_payload_is_72_bytes_without_padding},
    {"small_payloads_have_their_pinned_sizes", t_small_payloads_have_their_pinned_sizes},
    {"request_and_outcome_payloads_are_72_bytes", t_request_and_outcome_payloads_are_72_bytes},
    {"record_change_view_and_slices_have_their_pinned_sizes", t_record_change_view_and_slices_have_their_pinned_sizes},
    {"type_table_passes_the_check_and_keeps_ids_in_range", t_type_table_passes_the_check_and_keeps_ids_in_range},
    {"module_exports_two_folds_and_two_reactors", t_module_exports_two_folds_and_two_reactors},
    {"wiring_with_the_calendar_and_the_tick_validates", t_wiring_with_the_calendar_and_the_tick_validates},
    {"no_reactor_consumes_a_fact", t_no_reactor_consumes_a_fact})
