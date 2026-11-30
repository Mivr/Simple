#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

static void t_the_raise_payload_is_laid_out_as_wave3_fixes_it(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(notify_raise_t), 72);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, kind), 0);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, subsystem), 2);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, reserved), 3);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, night), 8);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, raised_utc), 12);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, subject), 16);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, amount_cents), 32);
    CHECK_EQ_U64(t, offsetof(notify_raise_t, title), 40);
}

static void t_the_opened_payload_carries_no_id(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(notify_opened_t), 72);
    CHECK_EQ_U64(t, offsetof(notify_opened_t, raised_utc), 0);
    CHECK_EQ_U64(t, offsetof(notify_opened_t, amount_cents), 8);
    CHECK_EQ_U64(t, offsetof(notify_opened_t, subject), 16);
    CHECK_EQ_U64(t, offsetof(notify_opened_t, title), 32);
    CHECK_EQ_U64(t, offsetof(notify_opened_t, night), 64);
    CHECK_EQ_U64(t, offsetof(notify_opened_t, kind), 68);
    CHECK_EQ_U64(t, offsetof(notify_opened_t, reserved), 70);
}

static void t_the_done_and_rejected_payloads_have_no_padding(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(notify_done_t), 24);
    CHECK_EQ_U64(t, offsetof(notify_done_t, id), 0);
    CHECK_EQ_U64(t, offsetof(notify_done_t, person), 4);
    CHECK_EQ_U64(t, offsetof(notify_done_t, done_utc), 8);
    CHECK_EQ_U64(t, offsetof(notify_done_t, note_len), 16);
    CHECK_EQ_U64(t, offsetof(notify_done_t, reserved), 18);
    CHECK_EQ_U64(t, sizeof(notify_rejected_t), 8);
    CHECK_EQ_U64(t, offsetof(notify_rejected_t, command), 4);
    CHECK_EQ_U64(t, offsetof(notify_rejected_t, reason), 6);
    CHECK_EQ_U64(t, offsetof(notify_rejected_t, reserved), 7);
}

static void t_the_record_has_the_contract_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(notify_record_t), 88);
    CHECK_EQ_U64(t, offsetof(notify_record_t, done_utc), 8);
    CHECK_EQ_U64(t, offsetof(notify_record_t, amount_cents), 16);
    CHECK_EQ_U64(t, offsetof(notify_record_t, subject), 24);
    CHECK_EQ_U64(t, offsetof(notify_record_t, title), 40);
    CHECK_EQ_U64(t, offsetof(notify_record_t, night), 72);
    CHECK_EQ_U64(t, offsetof(notify_record_t, done_by), 76);
    CHECK_EQ_U64(t, offsetof(notify_record_t, kind), 80);
    CHECK_EQ_U64(t, offsetof(notify_record_t, state), 82);
    CHECK_EQ_U64(t, offsetof(notify_record_t, note_len), 84);
}

static void t_both_slices_and_the_filter_have_the_contract_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(notify_slice_t), 188432);
    CHECK_EQ_U64(t, offsetof(notify_slice_t, index), 180224);
    CHECK_EQ_U64(t, offsetof(notify_slice_t, n_records), 188416);
    CHECK_EQ_U64(t, offsetof(notify_slice_t, n_open), 188420);
    CHECK_EQ_U64(t, offsetof(notify_slice_t, n_rejected), 188424);
    CHECK_EQ_U64(t, offsetof(notify_slice_t, n_ignored), 188428);
    CHECK_EQ_U64(t, sizeof(notify_note_ref_t), 12);
    CHECK_EQ_U64(t, offsetof(notify_note_ref_t, state), 8);
    CHECK_EQ_U64(t, sizeof(notify_notes_t), 155656);
    CHECK_EQ_U64(t, offsetof(notify_notes_t, n_ignored), 4);
    CHECK_EQ_U64(t, offsetof(notify_notes_t, refs), 8);
    CHECK_EQ_U64(t, offsetof(notify_notes_t, pool), 24584);
    CHECK_EQ_U64(t, sizeof(notify_filter_t), 12);
    CHECK_EQ_U64(t, offsetof(notify_filter_t, to_day), 4);
    CHECK_EQ_U64(t, offsetof(notify_filter_t, show), 8);
}

static const ev_type_t *row(uint16_t type) {
    size_t position;
    for (position = 0; position < notify_n_types; position++) {
        if (notify_types[position].id == type) return &notify_types[position];
    }
    return NULL;
}

static bool row_is(uint16_t type, uint8_t class_of, size_t bytes, const char *name) {
    const ev_type_t *found = row(type);
    return found != NULL && found->ver == NOTIFY_TYPE_VERSION && found->cls == class_of &&
           found->payload == bytes && strcmp(found->name, name) == 0;
}

static void t_the_type_table_passes_ev_table_check_in_contract_order(ctest_t *t) {
    static const uint16_t order[] = {NOTIFY_MARK_DONE, NOTIFY_PUT_NOTE, NOTIFY_OPENED, NOTIFY_DONE,
                                     NOTIFY_NOTE_SET, NOTIFY_REJECTED, NOTIFY_RAISE};
    size_t position;
    CHECK(t, ev_table_check(notify_types, notify_n_types));
    CHECK_EQ_U64(t, notify_n_types, 7);
    for (position = 0; position < notify_n_types; position++) {
        CHECK_EQ_U64(t, notify_types[position].id, order[position]);
    }
    CHECK(t, row_is(NOTIFY_MARK_DONE, EV_EPHEMERAL, 24, "notify.mark_done"));
    CHECK(t, row_is(NOTIFY_PUT_NOTE, EV_EPHEMERAL, 72, "notify.put_note"));
    CHECK(t, row_is(NOTIFY_OPENED, EV_DURABLE, 72, "notify.opened"));
    CHECK(t, row_is(NOTIFY_DONE, EV_DURABLE, 24, "notify.done"));
    CHECK(t, row_is(NOTIFY_NOTE_SET, EV_DURABLE, 72, "notify.note_set"));
    CHECK(t, row_is(NOTIFY_REJECTED, EV_DURABLE, 8, "notify.rejected"));
    CHECK(t, row_is(NOTIFY_RAISE, EV_EPHEMERAL, 72, "notify.raise"));
}

static void t_the_type_ids_sit_in_the_notify_range(ctest_t *t) {
    CHECK_EQ_U64(t, NOTIFY_MARK_DONE, 0x0B00);
    CHECK_EQ_U64(t, NOTIFY_PUT_NOTE, 0x0B01);
    CHECK_EQ_U64(t, NOTIFY_OPENED, 0x0B40);
    CHECK_EQ_U64(t, NOTIFY_DONE, 0x0B41);
    CHECK_EQ_U64(t, NOTIFY_NOTE_SET, 0x0B42);
    CHECK_EQ_U64(t, NOTIFY_REJECTED, 0x0B43);
    CHECK_EQ_U64(t, NOTIFY_RAISE, 0x0B80);
    CHECK_EQ_U64(t, NOTIFY_SLICE, 40);
    CHECK_EQ_U64(t, NOTIFY_NOTES_SLICE, 41);
    CHECK_EQ_U64(t, NOTIFY_RANK, 4);
}

static void t_the_module_wires_two_folds_and_one_reactor(ctest_t *t) {
    const club_reactor_t *reactor = &alerts_module.reactors[0];
    CHECK_EQ_STR(t, alerts_module.name, "notify");
    CHECK(t, alerts_module.types == notify_types);
    CHECK_EQ_U64(t, alerts_module.n_types, 7);
    CHECK_EQ_U64(t, alerts_module.n_folds, 2);
    CHECK_EQ_U64(t, alerts_module.folds[0].slice, NOTIFY_SLICE);
    CHECK_EQ_U64(t, alerts_module.folds[0].bytes, sizeof(notify_slice_t));
    CHECK_EQ_U64(t, alerts_module.folds[0].n_in, 3);
    CHECK_EQ_U64(t, alerts_module.folds[1].slice, NOTIFY_NOTES_SLICE);
    CHECK_EQ_U64(t, alerts_module.folds[1].bytes, sizeof(notify_notes_t));
    CHECK_EQ_U64(t, alerts_module.folds[1].n_in, 2);
    CHECK_EQ_U64(t, alerts_module.n_reactors, 1);
    CHECK_EQ_U64(t, reactor->n_in, 3);
    CHECK_EQ_U64(t, reactor->n_reads, 2);
    CHECK_EQ_U64(t, reactor->reads[0], NOTIFY_SLICE);
    CHECK_EQ_U64(t, reactor->reads[1], NOTIFY_NOTES_SLICE);
    CHECK_EQ_U64(t, reactor->n_emits, 4);
    CHECK_EQ_U64(t, reactor->max_emit, 1);
    CHECK_EQ_U64(t, reactor->rank, NOTIFY_RANK);
}

CTEST_SUITE("alerts_layout",
    {"the_raise_payload_is_laid_out_as_wave3_fixes_it", t_the_raise_payload_is_laid_out_as_wave3_fixes_it},
    {"the_opened_payload_carries_no_id", t_the_opened_payload_carries_no_id},
    {"the_done_and_rejected_payloads_have_no_padding", t_the_done_and_rejected_payloads_have_no_padding},
    {"the_record_has_the_contract_layout", t_the_record_has_the_contract_layout},
    {"both_slices_and_the_filter_have_the_contract_sizes", t_both_slices_and_the_filter_have_the_contract_sizes},
    {"the_type_table_passes_ev_table_check_in_contract_order",
     t_the_type_table_passes_ev_table_check_in_contract_order},
    {"the_type_ids_sit_in_the_notify_range", t_the_type_ids_sit_in_the_notify_range},
    {"the_module_wires_two_folds_and_one_reactor", t_the_module_wires_two_folds_and_one_reactor})
