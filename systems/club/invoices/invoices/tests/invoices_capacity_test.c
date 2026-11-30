#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static void fold_files(uint32_t count) {
    uint32_t invoice;
    for (invoice = g_world.slice.n_records + 1u; invoice <= count; invoice++) {
        invoices_file_t file = invfx_file(invoice, INVFX_NOW_UTC);
        ev_t fact;
        file.invoice = invoice;
        fact = invfx_ev(INVOICES_FILE_ADDED, &file, sizeof file);
        invfx_fold(&g_world, &fact);
    }
}

static void leave_pool_bytes(uint32_t free_bytes) {
    g_world.texts.used = INVOICES_TEXT_POOL - free_bytes;
}

static void fill_ibans(uint32_t count) {
    uint32_t entry;
    for (entry = 0; entry < count; entry++) {
        invoices_iban_t *iban = &g_world.slice.ibans[entry];
        invfx_make_iban(100000u + entry, iban->iban);
        iban->len = 22;
    }
    g_world.slice.n_ibans = count;
}

static unsigned run(uint16_t type, const void *payload, size_t bytes) {
    return invfx_run(&g_world, type, payload, bytes, g_out);
}

static void t_the_last_record_is_accepted_and_one_more_is_full(ctest_t *test) {
    invoices_file_t file = invfx_file(INVOICES_CAP, INVFX_NOW_UTC);
    invoices_space_t space;
    reset();
    fold_files(INVOICES_CAP - 1u);
    CHECK_EQ_U64(test, g_world.slice.n_records, INVOICES_CAP - 1u);
    CHECK(test, invfx_answered(run(INVOICES_ADD_FILE, &file, sizeof file), g_out, INVOICES_FILE_ADDED));
    CHECK_EQ_U64(test, g_world.slice.n_records, INVOICES_CAP);
    CHECK(test, invoices_exists(&g_world.slice, INVOICES_CAP));
    file = invfx_file(INVOICES_CAP + 1u, INVFX_NOW_UTC);
    CHECK(test, invfx_refused(run(INVOICES_ADD_FILE, &file, sizeof file), g_out, INVOICES_REJECT_FULL));
    file = invfx_file(17, INVFX_NOW_UTC);
    CHECK_EQ_U64(test, run(INVOICES_ADD_FILE, &file, sizeof file), 0);
    CHECK(test, invoices_space(&g_world.slice, &g_world.texts, &space));
    CHECK_EQ_U64(test, space.records_free, 0);
    CHECK(test, !invoices_exists(&g_world.slice, INVOICES_CAP + 1u));
}

static void t_the_last_pool_bytes_take_a_file_and_one_less_does_not(ctest_t *test) {
    invoices_file_t file = invfx_file(1, INVFX_NOW_UTC);
    uint32_t needed = (uint32_t)file.path_len + file.drive_id_len;
    invoices_space_t space;
    reset();
    leave_pool_bytes(needed - 1u);
    CHECK(test, invfx_refused(run(INVOICES_ADD_FILE, &file, sizeof file), g_out, INVOICES_REJECT_TEXTS_FULL));
    leave_pool_bytes(needed);
    CHECK(test, invfx_answered(run(INVOICES_ADD_FILE, &file, sizeof file), g_out, INVOICES_FILE_ADDED));
    CHECK(test, invoices_space(&g_world.slice, &g_world.texts, &space));
    CHECK_EQ_U64(test, space.text_free, 0);
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_PATH, invfx_path));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_DRIVE_ID, invfx_drive_id));
    CHECK_EQ_U64(test, g_world.texts.n_refused, 0);
}

static void t_every_text_declaring_command_needs_its_pool_bytes(ctest_t *test) {
    invoices_reading_t reading = invfx_reading(1, invfx_today(), 0);
    invoices_reading_t correction = invfx_correction(1, (uint16_t)(1u << (INVOICES_FIELD_NUMBER - 1u)));
    invoices_mark_t verdict = invfx_mark(1, 30);
    invoices_payment_t elsewhere = invfx_payment(1, INVOICES_PAID_ELSEWHERE, 0);
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    reading.supplier_len = 20, reading.number_len = 10, reading.vat_no_len = 11, reading.note_len = 9;
    leave_pool_bytes(49);
    CHECK(test, invfx_refused(run(INVOICES_PUT_READING, &reading, sizeof reading), g_out, INVOICES_REJECT_TEXTS_FULL));
    leave_pool_bytes(50);
    CHECK(test, invfx_answered(run(INVOICES_PUT_READING, &reading, sizeof reading), g_out, INVOICES_READING_SET));
    correction.number_len = 12;
    leave_pool_bytes(11);
    CHECK(test, invfx_refused(run(INVOICES_CORRECT, &correction, sizeof correction), g_out,
                              INVOICES_REJECT_TEXTS_FULL));
    leave_pool_bytes(12);
    CHECK(test, invfx_answered(run(INVOICES_CORRECT, &correction, sizeof correction), g_out, INVOICES_CORRECTED));
    elsewhere.note_len = 25;
    leave_pool_bytes(24);
    CHECK(test, invfx_refused(run(INVOICES_SET_PAYMENT, &elsewhere, sizeof elsewhere), g_out,
                              INVOICES_REJECT_TEXTS_FULL));
    leave_pool_bytes(25);
    CHECK(test, invfx_answered(run(INVOICES_SET_PAYMENT, &elsewhere, sizeof elsewhere), g_out, INVOICES_PAYMENT_SET));
    elsewhere.paid_by = INVOICES_PAID_BY_NONE, elsewhere.note_len = 0;
    CHECK(test, invfx_answered(run(INVOICES_SET_PAYMENT, &elsewhere, sizeof elsewhere), g_out, INVOICES_PAYMENT_SET));
    leave_pool_bytes(29);
    CHECK(test, invfx_refused(run(INVOICES_MARK, &verdict, sizeof verdict), g_out, INVOICES_REJECT_TEXTS_FULL));
    leave_pool_bytes(30);
    CHECK(test, invfx_answered(run(INVOICES_MARK, &verdict, sizeof verdict), g_out, INVOICES_MARKED));
}

static void t_a_declaration_the_pool_cannot_hold_is_refused_by_the_fold(ctest_t *test) {
    invoices_file_t file = invfx_file(1, INVFX_NOW_UTC);
    ev_t fact;
    reset();
    file.invoice = 1;
    fact = invfx_ev(INVOICES_FILE_ADDED, &file, sizeof file);
    leave_pool_bytes(file.path_len);
    invfx_fold(&g_world, &fact);
    CHECK_EQ_U64(test, g_world.texts.n_refused, 1);
    CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_PATH));
    CHECK(test, !invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_DRIVE_ID));
    CHECK_EQ_U64(test, g_world.texts.refs[0][4].declared, 0);
}

static void t_the_last_iban_entry_is_taken_and_one_more_is_full(ctest_t *test) {
    char fresh[INVFX_IBAN_BYTES];
    invfx_words_t words = invfx_words();
    invoices_reading_t reading = invfx_reading(1, invfx_today(), 0);
    reset();
    fill_ibans(INVOICES_IBANS_CAP - 1u);
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    invfx_make_iban(7001, fresh);
    words.iban = fresh;
    CHECK(test, invfx_read(&g_world, &reading, &words));
    CHECK_EQ_U64(test, g_world.slice.n_ibans, INVOICES_IBANS_CAP);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->iban, INVOICES_IBANS_CAP);
    CHECK(test, invfx_is(invoices_iban(&g_world.slice, 1), fresh));
}

static void t_a_new_iban_while_the_table_is_full_is_refused(ctest_t *test) {
    char fresh[INVFX_IBAN_BYTES], known[INVFX_IBAN_BYTES];
    invoices_reading_t correction = invfx_correction(1, (uint16_t)(1u << (INVOICES_FIELD_IBAN - 1u)));
    textparts_part_t part;
    ev_t fact;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    fill_ibans(INVOICES_IBANS_CAP);
    invfx_make_iban(7001, fresh);
    invfx_make_iban(100000u + 5u, known);
    correction.codes = correction.fields;
    CHECK(test, invfx_answered(run(INVOICES_CORRECT, &correction, sizeof correction), g_out, INVOICES_CORRECTED));
    part = invfx_part(1, INVOICES_FIELD_IBAN, fresh, 0);
    CHECK(test, invfx_refused(run(INVOICES_PUT_TEXT, &part, sizeof part), g_out, INVOICES_REJECT_IBANS_FULL));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).field, INVOICES_FIELD_IBAN);
    fact = invfx_ev(INVOICES_TEXT_SET, &part, sizeof part);
    invoices_fold(&g_world.slice, &fact);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->pending, correction.fields);
    part = invfx_part(1, INVOICES_FIELD_IBAN, known, 0);
    CHECK(test, invfx_answered(run(INVOICES_PUT_TEXT, &part, sizeof part), g_out, INVOICES_TEXT_SET));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->iban, 6);
    CHECK_EQ_U64(test, g_world.slice.n_ibans, INVOICES_IBANS_CAP);
}

CTEST_SUITE("invoices_capacity",
    {"the_last_record_is_accepted_and_one_more_is_full", t_the_last_record_is_accepted_and_one_more_is_full},
    {"the_last_pool_bytes_take_a_file_and_one_less_does_not",
     t_the_last_pool_bytes_take_a_file_and_one_less_does_not},
    {"every_text_declaring_command_needs_its_pool_bytes", t_every_text_declaring_command_needs_its_pool_bytes},
    {"a_declaration_the_pool_cannot_hold_is_refused_by_the_fold",
     t_a_declaration_the_pool_cannot_hold_is_refused_by_the_fold},
    {"the_last_iban_entry_is_taken_and_one_more_is_full", t_the_last_iban_entry_is_taken_and_one_more_is_full},
    {"a_new_iban_while_the_table_is_full_is_refused", t_a_new_iban_while_the_table_is_full_is_refused})
