#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static const char k_long_path[] =
    "Фактури/2026/06/покупки/доставчик-напитки/фактура-0000004711-оригинал-сканиран-втори-път.pdf";

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static void reset_with_read(void) {
    invoices_reading_t reading;
    memset(&g_world, 0, sizeof g_world);
    (void)invfx_add(&g_world, 1);
    reading = invfx_reading(1, invfx_today(), 0);
    reading.supplier_len = (uint8_t)strlen(invfx_supplier_cyrillic);
    reading.number_len = (uint8_t)strlen(invfx_number);
    reading.codes = INVOICES_MASK_CODES;
    (void)invfx_run(&g_world, INVOICES_PUT_READING, &reading, sizeof reading, g_out);
}

static unsigned put(const textparts_part_t *part) {
    return invfx_run(&g_world, INVOICES_PUT_TEXT, part, sizeof *part, g_out);
}

static bool put_refused(const textparts_part_t *part, uint8_t reason) {
    return invfx_refused(put(part), g_out, reason);
}

static bool put_set(const textparts_part_t *part) {
    return invfx_answered(put(part), g_out, INVOICES_TEXT_SET);
}

static textparts_part_t supplier_part(size_t part) {
    return invfx_part(1, INVOICES_FIELD_SUPPLIER, invfx_supplier_cyrillic, part);
}

static void t_a_cyrillic_supplier_name_arrives_in_its_parts(ctest_t *test) {
    size_t parts = textparts_count(core_str_from_cstr(invfx_supplier_cyrillic)), part;
    reset_with_read();
    CHECK_EQ_U64(test, strlen(invfx_supplier_cyrillic), 120);
    CHECK_EQ_U64(test, parts, 3);
    for (part = 0; part < parts; part++) {
        textparts_part_t piece = supplier_part(part);
        CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER));
        CHECK(test, put_set(&piece));
    }
    CHECK(test, !invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER), invfx_supplier_cyrillic));
}

static void t_parts_out_of_order_or_beyond_the_length_are_refused(ctest_t *test) {
    textparts_part_t first = supplier_part(0), second = supplier_part(1), third = supplier_part(2);
    textparts_part_t longer = invfx_part(1, INVOICES_FIELD_NUMBER, "00000047110", 0);
    textparts_part_t shorter = invfx_part(1, INVOICES_FIELD_NUMBER, "000000471", 0);
    reset_with_read();
    CHECK(test, put_refused(&second, INVOICES_REJECT_TEXT_ORDER));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).field, INVOICES_FIELD_SUPPLIER);
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).invoice, 1);
    CHECK(test, put_set(&first));
    CHECK(test, put_refused(&third, INVOICES_REJECT_TEXT_ORDER));
    CHECK(test, put_refused(&longer, INVOICES_REJECT_TEXT_ORDER));
    CHECK(test, put_refused(&shorter, INVOICES_REJECT_TEXT_ORDER));
    CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_NUMBER));
}

static void t_part_zero_restarts_an_incomplete_text(ctest_t *test) {
    textparts_part_t first = supplier_part(0), second = supplier_part(1), third = supplier_part(2);
    reset_with_read();
    CHECK(test, put_set(&first));
    CHECK(test, put_set(&second));
    CHECK(test, put_set(&first));
    CHECK(test, put_refused(&third, INVOICES_REJECT_TEXT_ORDER));
    CHECK(test, put_set(&second));
    CHECK(test, put_set(&third));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER), invfx_supplier_cyrillic));
}

static void t_a_complete_text_sent_again_is_nothing_and_changed_is_done(ctest_t *test) {
    textparts_part_t number = invfx_part(1, INVOICES_FIELD_NUMBER, invfx_number, 0);
    textparts_part_t other = invfx_part(1, INVOICES_FIELD_NUMBER, "0000004712", 0);
    textparts_part_t second = supplier_part(1);
    reset_with_read();
    CHECK(test, put_set(&number));
    CHECK_EQ_U64(test, put(&number), 0);
    CHECK(test, put_refused(&other, INVOICES_REJECT_TEXT_DONE));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_SUPPLIER, invfx_supplier_cyrillic));
    CHECK_EQ_U64(test, put(&second), 0);
    second.text[0] = 'X';
    second.text[1] = 'Y';
    CHECK(test, put_refused(&second, INVOICES_REJECT_TEXT_DONE));
}

static void t_a_text_not_declared_and_an_unknown_owner_are_refused(ctest_t *test) {
    textparts_part_t note = invfx_part(1, INVOICES_FIELD_PERSON_NOTE, "late", 0);
    textparts_part_t vat = invfx_part(1, INVOICES_FIELD_VAT_NO, invfx_vat_no, 0);
    textparts_part_t stranger = invfx_part(2, INVOICES_FIELD_NUMBER, invfx_number, 0);
    textparts_part_t nobody = invfx_part(0, INVOICES_FIELD_NUMBER, invfx_number, 0);
    textparts_part_t garbled = invfx_part(1, INVOICES_FIELD_NUMBER, invfx_number, 0);
    reset_with_read();
    CHECK(test, put_refused(&note, INVOICES_REJECT_TEXT_ORDER));
    CHECK(test, put_refused(&vat, INVOICES_REJECT_TEXT_ORDER));
    CHECK(test, put_refused(&stranger, INVOICES_REJECT_UNKNOWN));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).invoice, 2);
    CHECK(test, put_refused(&nobody, INVOICES_REJECT_BAD_FIELD));
    garbled.owner[15] = 0xAB;
    CHECK(test, put_refused(&garbled, INVOICES_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).invoice, 0);
}

static void t_bad_parts_are_bad_fields(ctest_t *test) {
    textparts_part_t part;
    reset_with_read();
    part = invfx_part(1, INVOICES_FIELD_NUMBER, invfx_number, 0), part.len = 0;
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    part = invfx_part(1, INVOICES_FIELD_ISSUED, invfx_number, 0);
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    part = invfx_part(1, 21, invfx_number, 0);
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    part = invfx_part(1, INVOICES_FIELD_NUMBER, "0000\t04711", 0);
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    part = invfx_part(1, INVOICES_FIELD_NUMBER, "0000\x7f" "04711", 0);
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    part = invfx_part(1, INVOICES_FIELD_DRIVE_ID, "1Xmpl/Drive", 0);
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    part = invfx_part(1, INVOICES_FIELD_DRIVE_ID, "1Xmpl-Drive_ok", 0);
    CHECK(test, put_refused(&part, INVOICES_REJECT_TEXT_DONE));
}

static void t_each_code_format_is_checked(ctest_t *test) {
    static const char *const bad_eiks[] = {"20412345", "20412345A", "2041234540", "204 123 454"};
    static const char *const bad_ibans[] = {"bg31XMPL96611012345678", "B231XMPL96611012345678", "BGX1XMPL9661101",
                                            "BG31XMPL9661", "BG31XMPL96611012345678-"};
    static const char *const bad_bics[] = {"XMPLBG", "XMPLBGSFX", "XMP1BGSF", "xmplbgsf", "XMPLBGSF00A1"};
    static const char *const bad_vat[] = {"B2041", "204123454", "bg204123454", "BG2041234540000"};
    size_t position;
    textparts_part_t part;
    reset_with_read();
    for (position = 0; position < sizeof bad_eiks / sizeof bad_eiks[0]; position++) {
        part = invfx_part(1, INVOICES_FIELD_EIK, bad_eiks[position], 0);
        CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    }
    for (position = 0; position < sizeof bad_ibans / sizeof bad_ibans[0]; position++) {
        part = invfx_part(1, INVOICES_FIELD_IBAN, bad_ibans[position], 0);
        CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    }
    for (position = 0; position < sizeof bad_bics / sizeof bad_bics[0]; position++) {
        part = invfx_part(1, INVOICES_FIELD_BIC, bad_bics[position], 0);
        CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    }
    for (position = 0; position < sizeof bad_vat / sizeof bad_vat[0]; position++) {
        part = invfx_part(1, INVOICES_FIELD_VAT_NO, bad_vat[position], 0);
        CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    }
    part = invfx_part(1, INVOICES_FIELD_IBAN, "BG31XMPL96611012345679", 0);
    CHECK(test, put_set(&part));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_IBAN), "BG31XMPL96611012345679"));
    part = invfx_part(1, INVOICES_FIELD_EIK, "2041234540008", 0);
    CHECK(test, put_set(&part));
    part = invfx_part(1, INVOICES_FIELD_BIC, "XMPLBGSF001", 0);
    CHECK(test, put_set(&part));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_BIC), "XMPLBGSF001"));
}

static void t_a_code_part_is_one_whole_part(ctest_t *test) {
    textparts_part_t part = invfx_part(1, INVOICES_FIELD_EIK, invfx_eik, 0);
    reset_with_read();
    part.n_parts = 2;
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
    part.part = 1;
    CHECK(test, put_refused(&part, INVOICES_REJECT_BAD_FIELD));
}

static void t_a_code_part_not_pending_is_nothing_when_equal(ctest_t *test) {
    textparts_part_t eik = invfx_part(1, INVOICES_FIELD_EIK, invfx_eik, 0);
    textparts_part_t other = invfx_part(1, INVOICES_FIELD_EIK, invfx_eik_other, 0);
    textparts_part_t iban = invfx_part(1, INVOICES_FIELD_IBAN, invfx_iban, 0);
    textparts_part_t iban_other = invfx_part(1, INVOICES_FIELD_IBAN, invfx_iban_other, 0);
    reset_with_read();
    CHECK(test, put_set(&eik));
    CHECK_EQ_U64(test, put(&eik), 0);
    CHECK(test, put_refused(&other, INVOICES_REJECT_TEXT_ORDER));
    CHECK(test, put_set(&iban));
    CHECK_EQ_U64(test, put(&iban), 0);
    CHECK(test, put_refused(&iban_other, INVOICES_REJECT_TEXT_ORDER));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->pending, (uint16_t)(1u << (INVOICES_FIELD_BIC - 1u)));
}

static void t_ibans_are_interned_across_records(ctest_t *test) {
    reset_with_read();
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_IBAN, invfx_iban));
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, invfx_today(), 0), 2);
    CHECK_EQ_U64(test, g_world.slice.n_ibans, 1);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->iban, 1);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 2)->iban, 1);
    CHECK(test, invfx_is(invoices_iban(&g_world.slice, 2), invfx_iban));
}

static void t_a_long_path_arrives_in_parts(ctest_t *test) {
    invoices_file_t file = invfx_file(9, INVFX_NOW_UTC);
    reset_with_read();
    file.path_len = (uint8_t)strlen(k_long_path);
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_ADD_FILE, &file, sizeof file, g_out), g_out,
                               INVOICES_FILE_ADDED));
    CHECK(test, invfx_send(&g_world, 2, INVOICES_FIELD_PATH, k_long_path));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 2, INVOICES_FIELD_PATH), k_long_path));
    CHECK(test, invoices_text_waiting(&g_world.texts, 2, INVOICES_FIELD_DRIVE_ID));
}

CTEST_SUITE("invoices_text",
    {"a_cyrillic_supplier_name_arrives_in_its_parts", t_a_cyrillic_supplier_name_arrives_in_its_parts},
    {"parts_out_of_order_or_beyond_the_length_are_refused", t_parts_out_of_order_or_beyond_the_length_are_refused},
    {"part_zero_restarts_an_incomplete_text", t_part_zero_restarts_an_incomplete_text},
    {"a_complete_text_sent_again_is_nothing_and_changed_is_done",
     t_a_complete_text_sent_again_is_nothing_and_changed_is_done},
    {"a_text_not_declared_and_an_unknown_owner_are_refused", t_a_text_not_declared_and_an_unknown_owner_are_refused},
    {"bad_parts_are_bad_fields", t_bad_parts_are_bad_fields},
    {"each_code_format_is_checked", t_each_code_format_is_checked},
    {"a_code_part_is_one_whole_part", t_a_code_part_is_one_whole_part},
    {"a_code_part_not_pending_is_nothing_when_equal", t_a_code_part_not_pending_is_nothing_when_equal},
    {"ibans_are_interned_across_records", t_ibans_are_interned_across_records},
    {"a_long_path_arrives_in_parts", t_a_long_path_arrives_in_parts})
