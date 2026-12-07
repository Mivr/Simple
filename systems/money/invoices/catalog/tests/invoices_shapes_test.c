#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/tests/invoices_kit.h"

enum { EVENT_BYTES_MAX = 65536, HEAD_BYTES = 32, CALL_ROWS = 9 };

typedef struct entry_shape {
    const char *name;
    uint32_t fixed;
    ev_tail_form tail;
    uint32_t tail_max;
} entry_shape;

static const entry_shape shapes[INVOICES_OWN_ENTRIES] = {
    {"invoices.file_added", 40, EV_TAIL_TEXT, 319},
    {"invoices.reading_set", 128, EV_TAIL_TEXT, 326},
    {"invoices.corrected", 112, EV_TAIL_TEXT, 166},
    {"invoices.text_set", 8, EV_TAIL_TEXT, 255},
    {"invoices.marked", 16, EV_TAIL_TEXT, 160},
    {"invoices.payment_set", 16, EV_TAIL_TEXT, 160},
    {"invoices.rejected", 16, EV_TAIL_NONE, 0},
    {"invoices.submit_file", 72, EV_TAIL_TEXT, 319},
    {"invoices.submit_reading", 160, EV_TAIL_TEXT, 326},
    {"invoices.correct", 136, EV_TAIL_TEXT, 166},
    {"invoices.link_payment", 48, EV_TAIL_TEXT, 160},
    {"invoices.unlink_payment", 40, EV_TAIL_NONE, 0},
    {"invoices.mark_not_invoice", 40, EV_TAIL_TEXT, 160},
    {"invoices.set_payment", 16, EV_TAIL_TEXT, 160},
    {"invoices.answered_files", 56, EV_TAIL_TEXT, 4415},
    {"invoices.answered_list", 88, EV_TAIL_TEXT, 4216},
    {"invoices.raise_refused", 24, EV_TAIL_NONE, 0},
};

static const char *const call_rows[CALL_ROWS] = {
    "call.ticket.conn", "call.ticket.person", "call.ticket.tool", "call.ticket.caller", "call.ticket.reserved",
    "call.starts", "call.address.system", "call.address.slot", "call.args_bytes"};

static uint16_t fixed_index(const ev_entry *entry, const char *name) {
    return invoices_kit_index(entry->fields, entry->field_count, name);
}

static void t_every_own_entry_has_its_fixed_part_and_tail(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const ev_entry *entry = invoices_kit_own_entry(index);
        CHECK_EQ_STR(test, entry->name, shapes[index].name);
        CHECK_EQ_U64(test, entry->fixed_bytes, shapes[index].fixed);
        CHECK_EQ_I64(test, entry->tail, shapes[index].tail);
        CHECK_EQ_U64(test, entry->tail_max_bytes, shapes[index].tail_max);
        CHECK_EQ_U64(test, evcat_payload_max(entry), shapes[index].fixed + shapes[index].tail_max);
    }
}

static void t_every_fixed_part_fits_and_every_tail_is_aligned(ctest_t *test) {
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const ev_entry *entry = invoices_kit_own_entry(index);
        CHECK(test, entry->fixed_bytes <= 256);
        CHECK(test, entry->tail == EV_TAIL_NONE || entry->fixed_bytes % 8 == 0);
        CHECK(test, HEAD_BYTES + entry->fixed_bytes + entry->tail_max_bytes <= EVENT_BYTES_MAX);
        CHECK(test, entry->field_count <= EV_MAX_FIELDS);
    }
}

static bool has_call_prefix(uint16_t index) {
    return (index >= INVOICES_SUBMIT_FILE - INVOICES_FILE_ADDED && index <= INVOICES_MARK_NOT_INVOICE - INVOICES_FILE_ADDED) ||
           index == INVOICES_ANSWERED_FILES - INVOICES_FILE_ADDED || index == INVOICES_ANSWERED_LIST - INVOICES_FILE_ADDED;
}

static void t_every_request_and_answer_starts_with_the_call_prefix(ctest_t *test) {
    uint16_t found = 0;
    for (uint16_t index = 0; index < INVOICES_OWN_ENTRIES; index++) {
        const ev_entry *entry = invoices_kit_own_entry(index);
        if (!has_call_prefix(index)) {
            CHECK(test, strncmp(entry->fields[0].name, "call.", 5) != 0);
            continue;
        }
        found++;
        for (uint16_t row = 0; row < CALL_ROWS; row++) CHECK_EQ_STR(test, entry->fields[row].name, call_rows[row]);
        CHECK_EQ_U64(test, entry->fields[CALL_ROWS].offset, CALL_REQUEST_BYTES);
    }
    CHECK_EQ_U64(test, found, 8);
}

static void fill_texts(invoices_kit_payload *payload, const ev_entry *entry, const char *const *names,
                       const uint16_t *lengths) {
    uint32_t total = 0;
    invoices_kit_baseline(entry, payload);
    for (uint16_t part = 0; names[part] != NULL; part++) {
        invoices_kit_set(payload, entry, fixed_index(entry, names[part]), lengths[part]);
        total += lengths[part];
    }
    memset(payload->bytes + entry->fixed_bytes, 'x', total);
}

static void t_a_full_reading_fits_one_request(ctest_t *test) {
    static const char *const names[] = {"supplier_len", "number_len", "vat_no_len", "note_len", NULL};
    static const uint16_t lengths[] = {INVOICES_SUPPLIER_MAX, INVOICES_NUMBER_MAX, INVOICES_VAT_NO_MAX, INVOICES_NOTE_MAX};
    invoices_kit_payload payload;
    fill_texts(&payload, &invoices_submit_reading_entry, names, lengths);
    CHECK_EQ_U64(test, payload.length, sizeof(invoices_submit_reading) + 326);
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_submit_reading_entry, &payload), EVCAT_VALID);
    CHECK(test, EV_RECORD_EVENT_OVERHEAD + payload.length <= EVENT_BYTES_MAX);
    fill_texts(&payload, &invoices_reading_set_entry, names, lengths);
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_reading_set_entry, &payload), EVCAT_VALID);
}

static void t_a_full_file_fits_one_request(ctest_t *test) {
    static const char *const names[] = {"path_len", "drive_id_len", NULL};
    static const uint16_t lengths[] = {INVOICES_PATH_MAX, INVOICES_DRIVE_ID_MAX};
    invoices_kit_payload payload;
    fill_texts(&payload, &invoices_submit_file_entry, names, lengths);
    CHECK_EQ_U64(test, payload.length, sizeof(invoices_submit_file) + 319);
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_submit_file_entry, &payload), EVCAT_VALID);
    fill_texts(&payload, &invoices_file_added_entry, names, lengths);
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_file_added_entry, &payload), EVCAT_VALID);
}

static void t_a_121_byte_supplier_is_refused(ctest_t *test) {
    static const char *const names[] = {"supplier_len", NULL};
    static const uint16_t lengths[] = {INVOICES_SUPPLIER_MAX + 1};
    invoices_kit_payload payload;
    fill_texts(&payload, &invoices_submit_reading_entry, names, lengths);
    CHECK(test, invoices_kit_judge(&invoices_submit_reading_entry, &payload) != EVCAT_VALID);
}

static void t_a_request_to_submit_a_file_needs_both_texts(ctest_t *test) {
    static const char *const names[] = {"path_len", "drive_id_len", NULL};
    static const uint16_t lengths[] = {10, 0};
    invoices_kit_payload payload;
    fill_texts(&payload, &invoices_submit_file_entry, names, lengths);
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_submit_file_entry, &payload), EVCAT_OUT_OF_RANGE);
}

static void t_a_tail_that_differs_from_its_part_is_refused(ctest_t *test) {
    static const char *const names[] = {"note_len", NULL};
    static const uint16_t lengths[] = {20};
    invoices_kit_payload payload;
    fill_texts(&payload, &invoices_mark_not_invoice_entry, names, lengths);
    payload.length -= 1;
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_mark_not_invoice_entry, &payload), EVCAT_TAIL_MISMATCH);
}

static void t_the_facts_keep_the_old_layouts_less_the_removed_times(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(invoices_marked), 24 - 8);
    CHECK_EQ_U64(test, sizeof(invoices_payment_set), 24 - 8);
    CHECK_EQ_U64(test, sizeof(invoices_rejected), 16);
    CHECK_EQ_U64(test, sizeof(invoices_set_payment), 16);
    CHECK_EQ_U64(test, offsetof(invoices_file_added, modified_utc), 8);
    CHECK_EQ_U64(test, offsetof(invoices_file_added, checksum), 16);
    CHECK_EQ_U64(test, offsetof(invoices_reading_set, confidence), 48);
    CHECK_EQ_U64(test, offsetof(invoices_reading_set, iban), 88);
    CHECK_EQ_U64(test, offsetof(invoices_corrected, iban), 72);
}

CTEST_SUITE("invoices_shapes",
            {"every_own_entry_has_its_fixed_part_and_tail", t_every_own_entry_has_its_fixed_part_and_tail},
            {"every_fixed_part_fits_and_every_tail_is_aligned", t_every_fixed_part_fits_and_every_tail_is_aligned},
            {"every_request_and_answer_starts_with_the_call_prefix",
             t_every_request_and_answer_starts_with_the_call_prefix},
            {"a_full_reading_fits_one_request", t_a_full_reading_fits_one_request},
            {"a_full_file_fits_one_request", t_a_full_file_fits_one_request},
            {"a_121_byte_supplier_is_refused", t_a_121_byte_supplier_is_refused},
            {"a_request_to_submit_a_file_needs_both_texts", t_a_request_to_submit_a_file_needs_both_texts},
            {"a_tail_that_differs_from_its_part_is_refused", t_a_tail_that_differs_from_its_part_is_refused},
            {"the_facts_keep_the_old_layouts_less_the_removed_times",
             t_the_facts_keep_the_old_layouts_less_the_removed_times})
