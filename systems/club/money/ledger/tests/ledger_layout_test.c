#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

static void t_entry_payload_offsets_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(ledger_entry_t), 72);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, entry), 0);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, night), 4);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, amount_cents), 8);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, recorded_by), 12);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, recorded_utc), 16);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, import_key), 24);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, replaces), 28);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, direction), 32);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, kind), 33);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, category), 34);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, till), 35);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, flags), 36);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, reserved), 37);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, note_len), 38);
    CHECK_EQ_U64(t, offsetof(ledger_entry_t, counterparty), 40);
}

static void t_void_and_rejected_payload_offsets_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(ledger_void_t), 72);
    CHECK_EQ_U64(t, offsetof(ledger_void_t, voided_by), 4);
    CHECK_EQ_U64(t, offsetof(ledger_void_t, voided_utc), 8);
    CHECK_EQ_U64(t, offsetof(ledger_void_t, number), 16);
    CHECK_EQ_U64(t, offsetof(ledger_void_t, flags), 18);
    CHECK_EQ_U64(t, offsetof(ledger_void_t, reason_len), 19);
    CHECK_EQ_U64(t, offsetof(ledger_void_t, reason), 20);
    CHECK_EQ_U64(t, sizeof(ledger_rejected_t), 16);
    CHECK_EQ_U64(t, offsetof(ledger_rejected_t, night), 4);
    CHECK_EQ_U64(t, offsetof(ledger_rejected_t, command), 8);
    CHECK_EQ_U64(t, offsetof(ledger_rejected_t, reason), 10);
    CHECK_EQ_U64(t, offsetof(ledger_rejected_t, field), 11);
    CHECK_EQ_U64(t, offsetof(ledger_rejected_t, import_key), 12);
    CHECK_EQ_U64(t, sizeof(textparts_part_t), 72);
}

static void t_count_payload_offsets_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(ledger_count_t), 72);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, night), 4);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, counted_cents), 8);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, recorded_by), 12);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, counted_utc), 16);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, book_cents), 24);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, import_key), 32);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, correction_entry), 36);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, coins_cents), 40);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, pieces), 44);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, flags), 62);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, reserved), 63);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, note_len), 64);
    CHECK_EQ_U64(t, offsetof(ledger_count_t, reserved2), 66);
}

static void t_records_and_slices_have_their_pinned_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(ledger_record_t), 32);
    CHECK_EQ_U64(t, offsetof(ledger_record_t, recorded_utc), 16);
    CHECK_EQ_U64(t, offsetof(ledger_record_t, direction), 24);
    CHECK_EQ_U64(t, offsetof(ledger_record_t, flags), 28);
    CHECK_EQ_U64(t, sizeof(ledger_void_record_t), 24);
    CHECK_EQ_U64(t, offsetof(ledger_void_record_t, replaced_by), 16);
    CHECK_EQ_U64(t, sizeof(ledger_slice_t), 259088);
    CHECK_EQ_U64(t, offsetof(ledger_slice_t, counts), 196608);
    CHECK_EQ_U64(t, offsetof(ledger_slice_t, voids), 233472);
    CHECK_EQ_U64(t, offsetof(ledger_slice_t, order), 245760);
    CHECK_EQ_U64(t, offsetof(ledger_slice_t, n_entries), 259072);
    CHECK_EQ_U64(t, sizeof(ledger_text_ref_t), 12);
    CHECK_EQ_U64(t, sizeof(ledger_reason_ref_t), 8);
    CHECK_EQ_U64(t, sizeof(ledger_texts_t), 1132560);
    CHECK_EQ_U64(t, offsetof(ledger_texts_t, counts), 73744);
    CHECK_EQ_U64(t, offsetof(ledger_texts_t, voids), 79888);
    CHECK_EQ_U64(t, offsetof(ledger_texts_t, pool), 83984);
}

static void t_views_have_their_pinned_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(ledger_view_t), 24);
    CHECK_EQ_U64(t, offsetof(ledger_view_t, balance_cents), 16);
    CHECK_EQ_U64(t, sizeof(ledger_count_view_t), 48);
    CHECK_EQ_U64(t, offsetof(ledger_count_view_t, since_entries), 40);
    CHECK_EQ_U64(t, sizeof(ledger_filter_t), 16);
    CHECK_EQ_U64(t, offsetof(ledger_filter_t, directions), 12);
    CHECK_EQ_U64(t, sizeof(ledger_totals_t), 2848);
    CHECK_EQ_U64(t, offsetof(ledger_totals_t, cents), 72);
    CHECK_EQ_U64(t, offsetof(ledger_totals_t, entries), 1920);
    CHECK_EQ_U64(t, sizeof(ledger_space_t), 16);
}

static void t_type_table_passes_the_check_and_keeps_its_ids(ctest_t *t) {
    static const uint16_t ids[] = {0x0520, 0x0521, 0x0522, 0x0523, 0x0524, 0x0525,
                                   0x0560, 0x0561, 0x0562, 0x0563, 0x0564};
    size_t slot;
    CHECK(t, ev_table_check(ledger_types, ledger_n_types));
    CHECK_EQ_U64(t, ledger_n_types, 11);
    for (slot = 0; slot < ledger_n_types; slot++) {
        bool command = slot < 6;
        CHECK_EQ_U64(t, ledger_types[slot].id, ids[slot]);
        CHECK_EQ_U64(t, ledger_types[slot].ver, 1);
        CHECK_EQ_U64(t, ledger_types[slot].cls, command ? EV_EPHEMERAL : EV_DURABLE);
        CHECK_EQ_U64(t, ledger_types[slot].payload, ids[slot] == LEDGER_REJECTED ? 16 : 72);
    }
    CHECK_EQ_U64(t, LEDGER_SLICE, 18);
    CHECK_EQ_U64(t, LEDGER_TEXTS_SLICE, 19);
}

static void t_module_exports_two_folds_and_one_reactor(ctest_t *t) {
    const club_reactor_t *reactor = &ledger_module.reactors[0];
    CHECK_EQ_STR(t, ledger_module.name, "ledger");
    CHECK_EQ_U64(t, ledger_module.n_folds, 2);
    CHECK_EQ_U64(t, ledger_module.folds[0].slice, LEDGER_SLICE);
    CHECK_EQ_U64(t, ledger_module.folds[0].bytes, sizeof(ledger_slice_t));
    CHECK_EQ_U64(t, ledger_module.folds[0].n_in, 4);
    CHECK_EQ_U64(t, ledger_module.folds[1].slice, LEDGER_TEXTS_SLICE);
    CHECK_EQ_U64(t, ledger_module.folds[1].bytes, sizeof(ledger_texts_t));
    CHECK_EQ_U64(t, ledger_module.folds[1].n_in, 4);
    CHECK_EQ_U64(t, ledger_module.n_reactors, 1);
    CHECK_EQ_U64(t, reactor->n_in, 6);
    CHECK_EQ_U64(t, reactor->n_emits, 5);
    CHECK_EQ_U64(t, reactor->n_reads, 2);
    CHECK_EQ_U64(t, reactor->reads[0], LEDGER_SLICE);
    CHECK_EQ_U64(t, reactor->reads[1], LEDGER_TEXTS_SLICE);
    CHECK_EQ_U64(t, reactor->max_emit, LEDGER_MAX_EMIT);
    CHECK_EQ_U64(t, reactor->rank, CLUB_RANK_DOMAIN);
}

static void t_no_reactor_consumes_a_fact(ctest_t *t) {
    const club_reactor_t *reactor = &ledger_module.reactors[0];
    uint8_t slot;
    for (slot = 0; slot < reactor->n_in; slot++) {
        const ev_type_t *row = lgfx_row(reactor->in[slot]);
        CHECK(t, row != NULL && row->cls == EV_EPHEMERAL);
    }
}

static void t_wiring_of_the_module_validates(ctest_t *t) {
    rx_wiring_t wiring = lgfx_wiring();
    rxwire_report_t report;
    CHECK_EQ_U64(t, wiring.n_types, ledger_n_types);
    CHECK_EQ_U64(t, rxwire_validate(&wiring, &report), RXW_OK);
}

static void t_denominations_run_from_five_hundred_to_one_euro(ctest_t *t) {
    static const int32_t expected[LEDGER_DENOMINATIONS] = {50000, 20000, 10000, 5000, 2000, 1000, 500, 200, 100};
    CHECK_EQ_MEM(t, ledger_denomination_cents, sizeof expected, expected, sizeof expected);
}

CTEST_SUITE("ledger_layout",
    {"entry_payload_offsets_are_pinned", t_entry_payload_offsets_are_pinned},
    {"void_and_rejected_payload_offsets_are_pinned", t_void_and_rejected_payload_offsets_are_pinned},
    {"count_payload_offsets_are_pinned", t_count_payload_offsets_are_pinned},
    {"records_and_slices_have_their_pinned_sizes", t_records_and_slices_have_their_pinned_sizes},
    {"views_have_their_pinned_sizes", t_views_have_their_pinned_sizes},
    {"type_table_passes_the_check_and_keeps_its_ids", t_type_table_passes_the_check_and_keeps_its_ids},
    {"module_exports_two_folds_and_one_reactor", t_module_exports_two_folds_and_one_reactor},
    {"no_reactor_consumes_a_fact", t_no_reactor_consumes_a_fact},
    {"wiring_of_the_module_validates", t_wiring_of_the_module_validates},
    {"denominations_run_from_five_hundred_to_one_euro", t_denominations_run_from_five_hundred_to_one_euro})
