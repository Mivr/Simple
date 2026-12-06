#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/catalog/tests/books_kit.h"

enum { EVENT_BYTES_MAX = 65536, HEAD_BYTES = 32, CALL_ROWS = 9 };

typedef struct entry_shape {
    const char *name;
    uint32_t fixed;
    ev_tail_form tail;
    uint32_t tail_max;
    uint32_t record;
} entry_shape;

static const entry_shape shapes[BOOKS_OWN_ENTRIES] = {
    {"books.bankbook_account_set", 72, EV_TAIL_NONE, 0, 0},
    {"books.bankbook_statement_set", 64, EV_TAIL_NONE, 0, 0},
    {"books.bankbook_line_set", 72, EV_TAIL_TEXT, 314, 0},
    {"books.bankbook_text_set", 8, EV_TAIL_TEXT, 140, 0},
    {"books.bankbook_rejected", 16, EV_TAIL_NONE, 0, 0},
    {"books.bankbook_voided", 16, EV_TAIL_NONE, 0, 0},
    {"books.recon_member_added", 40, EV_TAIL_TEXT, 160, 0},
    {"books.recon_dissolved", 16, EV_TAIL_TEXT, 160, 0},
    {"books.recon_text_set", 8, EV_TAIL_TEXT, 160, 0},
    {"books.recon_rejected", 16, EV_TAIL_NONE, 0, 0},
    {"books.fiscal_device_set", 72, EV_TAIL_NONE, 0, 0},
    {"books.fiscal_report_set", 72, EV_TAIL_NONE, 0, 0},
    {"books.fiscal_rejected", 16, EV_TAIL_NONE, 0, 0},
    {"books.monthend_marked", 64, EV_TAIL_NONE, 0, 0},
    {"books.monthend_closed", 64, EV_TAIL_NONE, 0, 0},
    {"books.monthend_reopened", 64, EV_TAIL_NONE, 0, 0},
    {"books.monthend_class_set", 24, EV_TAIL_NONE, 0, 0},
    {"books.monthend_rejected", 16, EV_TAIL_NONE, 0, 0},
    {"books.set_account", 104, EV_TAIL_NONE, 0, 0},
    {"books.submit_statement", 88, EV_TAIL_NONE, 0, 0},
    {"books.submit_lines", 40, EV_TAIL_RECORDS, 18800, 376},
    {"books.suggest", 48, EV_TAIL_NONE, 0, 0},
    {"books.apply_suggestions", 40, EV_TAIL_NONE, 0, 0},
    {"books.match", 216, EV_TAIL_RECORDS, 512, 16},
    {"books.unmatch", 40, EV_TAIL_TEXT, 160, 0},
    {"books.void", 40, EV_TAIL_NONE, 0, 0},
    {"books.monthend_confirm", 96, EV_TAIL_NONE, 0, 0},
    {"books.monthend_set_device", 104, EV_TAIL_NONE, 0, 0},
    {"books.monthend_submit_fiscal_report", 112, EV_TAIL_NONE, 0, 0},
    {"books.monthend_set_supplier_class", 48, EV_TAIL_NONE, 0, 0},
    {"books.monthend_close", 40, EV_TAIL_NONE, 0, 0},
    {"books.monthend_reopen", 96, EV_TAIL_NONE, 0, 0},
    {"books.answered_lines", 120, EV_TAIL_TEXT, 4096, 0},
    {"books.answered_batch", 40, EV_TAIL_RECORDS, 1200, 24},
    {"books.answered_match", 120, EV_TAIL_TEXT, 4096, 0},
    {"books.answered_status", 120, EV_TAIL_TEXT, 4096, 0},
    {"books.answered_pnl", 120, EV_TAIL_TEXT, 4096, 0},
    {"books.answered_devices", 120, EV_TAIL_TEXT, 4096, 0},
    {"books.answered_export", 120, EV_TAIL_TEXT, 4096, 0},
    {"books.raise_refused", 24, EV_TAIL_NONE, 0, 0},
};

static const char *const call_rows[CALL_ROWS] = {
    "call.ticket.conn", "call.ticket.person", "call.ticket.tool", "call.ticket.caller", "call.ticket.reserved",
    "call.starts", "call.address.system", "call.address.slot", "call.args_bytes"};

static void t_every_own_entry_has_its_fixed_part_and_tail(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const ev_entry *entry = books_kit_own_entry(index);
        CHECK_EQ_STR(test, entry->name, shapes[index].name);
        CHECK_EQ_U64(test, entry->fixed_bytes, shapes[index].fixed);
        CHECK_EQ_I64(test, entry->tail, shapes[index].tail);
        CHECK_EQ_U64(test, entry->tail_max_bytes, shapes[index].tail_max);
        CHECK_EQ_U64(test, entry->tail_record_bytes, shapes[index].record);
        CHECK_EQ_U64(test, evcat_payload_max(entry), shapes[index].fixed + shapes[index].tail_max);
    }
}

static void t_every_fixed_part_fits_and_every_tail_is_aligned(ctest_t *test) {
    for (uint16_t index = 0; index < BOOKS_OWN_ENTRIES; index++) {
        const ev_entry *entry = books_kit_own_entry(index);
        CHECK(test, entry->fixed_bytes <= 256);
        CHECK(test, entry->tail == EV_TAIL_NONE || entry->fixed_bytes % 8 == 0);
        CHECK(test, HEAD_BYTES + entry->fixed_bytes + entry->tail_max_bytes <= EVENT_BYTES_MAX);
        CHECK(test, entry->field_count <= EV_MAX_FIELDS);
    }
}

static void t_every_request_and_answer_starts_with_the_call_prefix(ctest_t *test) {
    for (uint16_t index = BOOKS_FACTS; index < BOOKS_OWN_ENTRIES - 1; index++) {
        const ev_entry *entry = books_kit_own_entry(index);
        for (uint16_t row = 0; row < CALL_ROWS; row++) CHECK_EQ_STR(test, entry->fields[row].name, call_rows[row]);
        CHECK_EQ_U64(test, entry->fields[CALL_ROWS].offset, CALL_REQUEST_BYTES);
    }
    for (uint16_t index = 0; index < BOOKS_FACTS; index++)
        CHECK(test, strncmp(books_kit_own_entry(index)->fields[0].name, "call.", 5) != 0);
}

static uint16_t fixed_index(const ev_entry *entry, const char *name) {
    return books_kit_index(entry->fields, entry->field_count, name);
}

static uint16_t record_index(const char *name) {
    return books_kit_index(books_submit_lines_entry.tail_fields, books_submit_lines_entry.tail_field_count, name);
}

static void fill_full_lines(books_kit_payload *payload, uint8_t count) {
    const ev_entry *entry = &books_submit_lines_entry;
    books_kit_baseline(entry, payload);
    books_kit_set(payload, entry, fixed_index(entry, "line_count"), count);
    books_kit_set_records(payload, entry, record_index("name_len"), BOOKS_NAME_MAX);
    books_kit_set_records(payload, entry, record_index("reference_len"), BOOKS_REFERENCE_MAX);
    books_kit_set_records(payload, entry, record_index("party_account_len"), BOOKS_PARTY_ACCOUNT_MAX);
    for (uint32_t offset = entry->fixed_bytes; offset < payload->length; offset += sizeof(books_line_put)) {
        memset(payload->bytes + offset + offsetof(books_line_put, name), 'n', BOOKS_NAME_MAX);
        memset(payload->bytes + offset + offsetof(books_line_put, reference), 'r', BOOKS_REFERENCE_MAX);
        memset(payload->bytes + offset + offsetof(books_line_put, party_account), 'P', BOOKS_PARTY_ACCOUNT_MAX);
    }
}

static void t_fifty_lines_fit_one_request(ctest_t *test) {
    books_kit_payload payload;
    fill_full_lines(&payload, BOOKS_SUBMIT_LINES_MAX);
    CHECK_EQ_U64(test, payload.length, sizeof(books_submit_lines) + 50 * sizeof(books_line_put));
    CHECK_EQ_I64(test, books_kit_field(&books_submit_lines_entry, "line_count")->role, EV_TAIL_COUNT);
    CHECK_EQ_I64(test, books_kit_judge(&books_submit_lines_entry, &payload), EVCAT_VALID);
    CHECK(test, EV_RECORD_EVENT_OVERHEAD + payload.length <= EVENT_BYTES_MAX);
    CHECK_EQ_U64(test, books_submit_lines_entry.tail_max_bytes, BOOKS_SUBMIT_LINES_MAX * sizeof(books_line_put));
    CHECK_EQ_U64(test, sizeof(books_line_put), 376);
}

static void t_a_51st_line_is_refused(ctest_t *test) {
    books_kit_payload payload;
    fill_full_lines(&payload, BOOKS_SUBMIT_LINES_MAX + 1);
    CHECK(test, books_kit_judge(&books_submit_lines_entry, &payload) != EVCAT_VALID);
    fill_full_lines(&payload, 0);
    CHECK_EQ_I64(test, books_kit_judge(&books_submit_lines_entry, &payload), EVCAT_OUT_OF_RANGE);
}

static void t_a_tail_that_differs_from_its_count_is_refused(ctest_t *test) {
    books_kit_payload payload;
    fill_full_lines(&payload, 3);
    payload.length -= sizeof(books_line_put);
    CHECK_EQ_I64(test, books_kit_judge(&books_submit_lines_entry, &payload), EVCAT_TAIL_MISMATCH);
}

static void t_fifty_line_results_fit_one_answer(ctest_t *test) {
    books_kit_payload payload;
    books_kit_baseline(&books_answered_batch_entry, &payload);
    books_kit_set(&payload, &books_answered_batch_entry, fixed_index(&books_answered_batch_entry, "line_count"),
                  BOOKS_SUBMIT_LINES_MAX);
    CHECK_EQ_U64(test, payload.length, sizeof(books_answered_batch) + 50 * sizeof(books_line_result));
    CHECK_EQ_I64(test, books_kit_judge(&books_answered_batch_entry, &payload), EVCAT_VALID);
    CHECK_EQ_I64(test, books_kit_field(&books_answered_batch_entry, "line_count")->role, EV_TAIL_COUNT);
}

static void t_a_match_of_32_members_fits_one_request(ctest_t *test) {
    books_kit_payload payload;
    uint16_t count = fixed_index(&books_match_entry, "member_count");
    books_kit_baseline(&books_match_entry, &payload);
    CHECK_EQ_I64(test, books_match_entry.fields[count].role, EV_TAIL_COUNT);
    books_kit_set(&payload, &books_match_entry, count, BOOKS_MATCH_MEMBERS_MAX);
    CHECK_EQ_U64(test, payload.length, sizeof(books_match) + 32 * sizeof(books_match_member));
    CHECK_EQ_I64(test, books_kit_judge(&books_match_entry, &payload), EVCAT_VALID);
    books_kit_set(&payload, &books_match_entry, count, BOOKS_MATCH_MEMBERS_MAX + 1);
    CHECK(test, books_kit_judge(&books_match_entry, &payload) != EVCAT_VALID);
}

static void t_the_facts_keep_the_old_layouts_less_the_removed_times(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(books_bankbook_account_set), 72);
    CHECK_EQ_U64(test, sizeof(books_bankbook_statement_set), 64);
    CHECK_EQ_U64(test, sizeof(books_bankbook_line_set), 72);
    CHECK_EQ_U64(test, sizeof(books_fiscal_device_set), 72);
    CHECK_EQ_U64(test, sizeof(books_fiscal_report_set), 72);
    CHECK_EQ_U64(test, offsetof(books_bankbook_line_set, bank_ref), 32);
    CHECK_EQ_U64(test, offsetof(books_bankbook_line_set, seq), 54);
    CHECK_EQ_U64(test, offsetof(books_recon_member_added, amount_cents), 24);
    CHECK_EQ_U64(test, offsetof(books_monthend_marked, note), 16);
    CHECK_EQ_U64(test, offsetof(books_monthend_closed, figures), 8);
    CHECK_EQ_U64(test, offsetof(books_bankbook_voided, person), 8);
}

CTEST_SUITE("books_shapes",
            {"every_own_entry_has_its_fixed_part_and_tail", t_every_own_entry_has_its_fixed_part_and_tail},
            {"every_fixed_part_fits_and_every_tail_is_aligned", t_every_fixed_part_fits_and_every_tail_is_aligned},
            {"every_request_and_answer_starts_with_the_call_prefix",
             t_every_request_and_answer_starts_with_the_call_prefix},
            {"fifty_lines_fit_one_request", t_fifty_lines_fit_one_request},
            {"a_51st_line_is_refused", t_a_51st_line_is_refused},
            {"a_tail_that_differs_from_its_count_is_refused", t_a_tail_that_differs_from_its_count_is_refused},
            {"fifty_line_results_fit_one_answer", t_fifty_line_results_fit_one_answer},
            {"a_match_of_32_members_fits_one_request", t_a_match_of_32_members_fits_one_request},
            {"the_facts_keep_the_old_layouts_less_the_removed_times",
             t_the_facts_keep_the_old_layouts_less_the_removed_times})
