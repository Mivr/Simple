#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static void t_file_and_reading_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(invoices_file_t), 72);
    CHECK_EQ_U64(test, offsetof(invoices_file_t, seen_utc), 8);
    CHECK_EQ_U64(test, offsetof(invoices_file_t, modified_utc), 16);
    CHECK_EQ_U64(test, offsetof(invoices_file_t, checksum), 24);
    CHECK_EQ_U64(test, offsetof(invoices_file_t, mime), 40);
    CHECK_EQ_U64(test, offsetof(invoices_file_t, path_len), 41);
    CHECK_EQ_U64(test, offsetof(invoices_file_t, drive_id_len), 42);
    CHECK_EQ_U64(test, offsetof(invoices_file_t, reserved), 43);
    CHECK_EQ_U64(test, sizeof(invoices_reading_t), 72);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, gross_cents), 24);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, currency), 28);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, outcome), 30);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, flags), 33);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, fields), 34);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, codes), 36);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, note_len), 41);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, review), 42);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, person), 44);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, confidence), 48);
    CHECK_EQ_U64(test, offsetof(invoices_reading_t, decided_utc), 64);
}

static void t_mark_payment_and_rejection_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(invoices_mark_t), 24);
    CHECK_EQ_U64(test, offsetof(invoices_mark_t, decided_utc), 8);
    CHECK_EQ_U64(test, offsetof(invoices_mark_t, verdict), 16);
    CHECK_EQ_U64(test, offsetof(invoices_mark_t, note_len), 17);
    CHECK_EQ_U64(test, sizeof(invoices_payment_t), 24);
    CHECK_EQ_U64(test, offsetof(invoices_payment_t, person), 8);
    CHECK_EQ_U64(test, offsetof(invoices_payment_t, paid_by), 12);
    CHECK_EQ_U64(test, offsetof(invoices_payment_t, note_len), 13);
    CHECK_EQ_U64(test, offsetof(invoices_payment_t, decided_utc), 16);
    CHECK_EQ_U64(test, sizeof(invoices_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(invoices_rejected_t, reference), 4);
    CHECK_EQ_U64(test, offsetof(invoices_rejected_t, command), 8);
    CHECK_EQ_U64(test, offsetof(invoices_rejected_t, reason), 10);
    CHECK_EQ_U64(test, offsetof(invoices_rejected_t, field), 11);
    CHECK_EQ_U64(test, sizeof(textparts_part_t), 72);
}

static void t_record_and_slices_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(invoices_record_t), 136);
    CHECK_EQ_U64(test, offsetof(invoices_record_t, checksum), 24);
    CHECK_EQ_U64(test, offsetof(invoices_record_t, paid_ref), 68);
    CHECK_EQ_U64(test, offsetof(invoices_record_t, pending), 82);
    CHECK_EQ_U64(test, offsetof(invoices_record_t, eik), 91);
    CHECK_EQ_U64(test, offsetof(invoices_record_t, bic), 104);
    CHECK_EQ_U64(test, offsetof(invoices_record_t, confidence), 116);
    CHECK_EQ_U64(test, offsetof(invoices_record_t, review), 132);
    CHECK_EQ_U64(test, sizeof(invoices_iban_t), 36);
    CHECK_EQ_U64(test, offsetof(invoices_slice_t, ibans), 1114112);
    CHECK_EQ_U64(test, offsetof(invoices_slice_t, n_records), 1150976);
    CHECK_EQ_U64(test, sizeof(invoices_slice_t), 1150992);
    CHECK_EQ_U64(test, sizeof(invoices_text_ref_t), 8);
    CHECK_EQ_U64(test, offsetof(invoices_texts_t, refs), 16);
    CHECK_EQ_U64(test, offsetof(invoices_texts_t, pool), 458768);
    CHECK_EQ_U64(test, sizeof(invoices_texts_t), 2031632);
    CHECK_EQ_U64(test, INVOICES_SLICE, 52);
    CHECK_EQ_U64(test, INVOICES_TEXTS_SLICE, 53);
}

static void t_type_ids_follow_the_contract_table(ctest_t *test) {
    CHECK_EQ_U64(test, INVOICES_ADD_FILE, 0x0E00);
    CHECK_EQ_U64(test, INVOICES_PUT_READING, 0x0E01);
    CHECK_EQ_U64(test, INVOICES_CORRECT, 0x0E02);
    CHECK_EQ_U64(test, INVOICES_PUT_TEXT, 0x0E03);
    CHECK_EQ_U64(test, INVOICES_MARK, 0x0E04);
    CHECK_EQ_U64(test, INVOICES_SET_PAYMENT, 0x0E05);
    CHECK_EQ_U64(test, INVOICES_FILE_ADDED, 0x0E40);
    CHECK_EQ_U64(test, INVOICES_READING_SET, 0x0E41);
    CHECK_EQ_U64(test, INVOICES_CORRECTED, 0x0E42);
    CHECK_EQ_U64(test, INVOICES_TEXT_SET, 0x0E43);
    CHECK_EQ_U64(test, INVOICES_MARKED, 0x0E44);
    CHECK_EQ_U64(test, INVOICES_PAYMENT_SET, 0x0E45);
    CHECK_EQ_U64(test, INVOICES_REJECTED, 0x0E46);
    CHECK_EQ_U64(test, NOTIFY_KIND_INVOICE_UNPAID, 0x0E01);
    CHECK_EQ_U64(test, INVOICES_SUBSYSTEM, 0x0E);
}

static void t_the_type_table_passes_the_event_check(ctest_t *test) {
    size_t row;
    CHECK(test, ev_table_check(invoices_types, invoices_n_types));
    CHECK_EQ_U64(test, invoices_n_types, 13);
    for (row = 0; row < invoices_n_types; row++) {
        bool command = invoices_types[row].id < INVOICES_FILE_ADDED;
        CHECK_EQ_U64(test, invoices_types[row].ver, INVOICES_TYPE_VERSION);
        CHECK_EQ_U64(test, invoices_types[row].cls, command ? EV_EPHEMERAL : EV_DURABLE);
    }
}

static void t_the_masks_name_their_fields(ctest_t *test) {
    CHECK_EQ_U64(test, INVOICES_MASK_TEXTS, (1u << 0) | (1u << 2) | (1u << 5));
    CHECK_EQ_U64(test, INVOICES_MASK_CODES, (1u << 1) | (1u << 3) | (1u << 4));
    CHECK_EQ_U64(test, INVOICES_MASK_NUMBERS, 0xFFC0);
    CHECK_EQ_U64(test, INVOICES_MASK_KEY, (1u << 0) | (1u << 1) | (1u << 5) | (1u << 6) | (1u << 11) | (1u << 12));
    CHECK_EQ_U64(test, INVOICES_MASK_PAYMENT, (1u << 1) | (1u << 3) | (1u << 11) | (1u << 12) | (1u << 14));
    CHECK_EQ_U64(test, INVOICES_MASK_TEXTS | INVOICES_MASK_CODES | INVOICES_MASK_NUMBERS, INVOICES_MASK_ALL);
}

static void t_the_request_status_values_follow_payreq(ctest_t *test) {
    CHECK_EQ_U64(test, INVOICES_REQUEST_UNKNOWN, PAYREQ_UNKNOWN);
    CHECK_EQ_U64(test, INVOICES_REQUEST_REQUESTED, PAYREQ_REQUESTED);
    CHECK_EQ_U64(test, INVOICES_REQUEST_PAID, PAYREQ_PAID);
    CHECK_EQ_U64(test, INVOICES_REQUEST_CANCELLED, PAYREQ_CANCELLED);
}

static void t_the_module_lists_its_folds_and_reactors(ctest_t *test) {
    const club_reactor_t *tick = &invoices_module.reactors[1];
    CHECK_EQ_U64(test, invoices_module.n_folds, 2);
    CHECK_EQ_U64(test, invoices_module.folds[0].slice, INVOICES_SLICE);
    CHECK_EQ_U64(test, invoices_module.folds[0].n_in, 7);
    CHECK_EQ_U64(test, invoices_module.folds[1].slice, INVOICES_TEXTS_SLICE);
    CHECK_EQ_U64(test, invoices_module.folds[1].n_in, 6);
    CHECK_EQ_U64(test, invoices_module.n_reactors, 2);
    CHECK_EQ_U64(test, invoices_module.reactors[0].n_in, 6);
    CHECK_EQ_U64(test, invoices_module.reactors[0].max_emit, 1);
    CHECK_EQ_U64(test, invoices_module.reactors[0].n_reads, 5);
    CHECK_EQ_U64(test, tick->n_in, 1);
    CHECK_EQ_U64(test, tick->in[0], CLUB_TICK);
    CHECK_EQ_U64(test, tick->emits[0], NOTIFY_RAISE);
    CHECK_EQ_U64(test, tick->max_emit, 1);
    CHECK_EQ_U64(test, tick->reads[3], NOTIFY_SLICE);
    CHECK_EQ_U64(test, tick->reads[4], PAYREQ_SLICE);
    CHECK(test, strcmp(tick->name, "invoices.unpaid") == 0);
}

CTEST_SUITE("invoices_layout",
    {"file_and_reading_payloads_are_pinned", t_file_and_reading_payloads_are_pinned},
    {"mark_payment_and_rejection_payloads_are_pinned", t_mark_payment_and_rejection_payloads_are_pinned},
    {"record_and_slices_are_pinned", t_record_and_slices_are_pinned},
    {"type_ids_follow_the_contract_table", t_type_ids_follow_the_contract_table},
    {"the_type_table_passes_the_event_check", t_the_type_table_passes_the_event_check},
    {"the_masks_name_their_fields", t_the_masks_name_their_fields},
    {"the_request_status_values_follow_payreq", t_the_request_status_values_follow_payreq},
    {"the_module_lists_its_folds_and_reactors", t_the_module_lists_its_folds_and_reactors})
