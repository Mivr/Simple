#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

enum { LOG_CAP = 256 };

static invfx_world_t g_live;
static invfx_world_t g_replay;
static ev_t g_log[LOG_CAP];
static size_t g_logged;
static unsigned g_refused;

static uint16_t bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static bool run(uint16_t type, const void *payload, size_t bytes) {
    ev_t out[INVFX_FACTS_CAP];
    unsigned emitted = invfx_run(&g_live, type, payload, bytes, out);
    if (emitted != 1 || g_logged >= LOG_CAP) return emitted == 0;
    if (out[0].h.type == INVOICES_REJECTED) g_refused++;
    g_log[g_logged++] = out[0];
    return true;
}

static bool send(uint32_t invoice, uint8_t field, const char *text) {
    size_t parts = textparts_count(core_str_from_cstr(text)), part;
    for (part = 0; part < parts; part++) {
        textparts_part_t piece = invfx_part(invoice, field, text, part);
        if (!run(INVOICES_PUT_TEXT, &piece, sizeof piece)) return false;
    }
    return true;
}

static bool add_file(uint32_t seed, const char *path) {
    invoices_file_t file = invfx_file(seed, INVFX_NOW_UTC - (int64_t)seed * INVFX_DAY_S);
    file.path_len = (uint8_t)strlen(path);
    return run(INVOICES_ADD_FILE, &file, sizeof file) && send(g_live.slice.n_records, INVOICES_FIELD_PATH, path) &&
           send(g_live.slice.n_records, INVOICES_FIELD_DRIVE_ID, invfx_drive_id);
}

static bool read_invoice(uint32_t invoice, const invfx_words_t *words) {
    invoices_reading_t reading = invfx_reading(invoice, invfx_today() - 30, invfx_today() - 2);
    reading = invfx_worded(&reading, words);
    reading.review = bit(INVOICES_FIELD_VAT);
    return run(INVOICES_PUT_READING, &reading, sizeof reading) &&
           send(invoice, INVOICES_FIELD_SUPPLIER, words->supplier) &&
           send(invoice, INVOICES_FIELD_NUMBER, words->number) &&
           send(invoice, INVOICES_FIELD_VAT_NO, words->vat_no) && send(invoice, INVOICES_FIELD_EIK, words->eik) &&
           send(invoice, INVOICES_FIELD_IBAN, words->iban) && send(invoice, INVOICES_FIELD_BIC, words->bic);
}

static bool skip_file(uint32_t invoice) {
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice, reading.outcome = INVOICES_SKIPPED, reading.note_len = 14;
    return run(INVOICES_PUT_READING, &reading, sizeof reading) &&
           send(invoice, INVOICES_FIELD_READER_NOTE, "a payroll list");
}

static bool correct_and_mark(void) {
    invoices_reading_t correction = invfx_correction(2, bit(INVOICES_FIELD_SUPPLIER) | bit(INVOICES_FIELD_IBAN) |
                                                            bit(INVOICES_FIELD_GROSS));
    invoices_mark_t verdict = invfx_mark(3, 13);
    correction.supplier_len = (uint8_t)strlen(invfx_supplier_cyrillic);
    correction.codes = bit(INVOICES_FIELD_IBAN);
    correction.gross_cents = 51000;
    return run(INVOICES_CORRECT, &correction, sizeof correction) &&
           send(2, INVOICES_FIELD_SUPPLIER, invfx_supplier_cyrillic) &&
           send(2, INVOICES_FIELD_IBAN, invfx_iban_other) && run(INVOICES_MARK, &verdict, sizeof verdict) &&
           send(3, INVOICES_FIELD_PERSON_NOTE, "a second scan");
}

static bool payments(void) {
    invoices_payment_t request = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_live, PAYREQ_REQUESTED));
    invoices_payment_t cash = invfx_payment(2, INVOICES_PAID_BY_LEDGER, 1);
    invoices_payment_t elsewhere = invfx_payment(1, INVOICES_PAID_ELSEWHERE, 0);
    invoices_payment_t unlink = invfx_payment(2, INVOICES_PAID_BY_NONE, 0);
    (void)invfx_cash(&g_live, invfx_today() - 29, 51000, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    elsewhere.note_len = 11;
    if (!run(INVOICES_SET_PAYMENT, &request, sizeof request) || !run(INVOICES_SET_PAYMENT, &cash, sizeof cash)) {
        return false;
    }
    invfx_set_request(&g_live, 1, PAYREQ_CANCELLED);
    return run(INVOICES_SET_PAYMENT, &elsewhere, sizeof elsewhere) &&
           send(1, INVOICES_FIELD_PERSON_NOTE, "owner card.") &&
           run(INVOICES_SET_PAYMENT, &unlink, sizeof unlink) && run(INVOICES_SET_PAYMENT, &cash, sizeof cash);
}

static bool refusals(void) {
    invoices_mark_t again = invfx_mark(3, 2);
    invoices_reading_t late = invfx_reading(1, invfx_today(), 0);
    textparts_part_t stray = invfx_part(9, INVOICES_FIELD_NUMBER, invfx_number, 0);
    return run(INVOICES_MARK, &again, sizeof again) && run(INVOICES_PUT_READING, &late, sizeof late) &&
           run(INVOICES_PUT_TEXT, &stray, sizeof stray);
}

static bool mixed_history(void) {
    invfx_words_t words = invfx_words(), other = invfx_words();
    memset(&g_live, 0, sizeof g_live);
    memset(&g_replay, 0, sizeof g_replay);
    g_logged = 0;
    g_refused = 0;
    other.eik = invfx_eik_other;
    other.number = "INV-2026-0042";
    return add_file(1, invfx_path) && add_file(2, "Фактури/2026/05/ф-0042.pdf") && add_file(3, invfx_path) &&
           add_file(4, "Inbox/payroll.xlsx") && read_invoice(1, &words) && read_invoice(2, &other) &&
           read_invoice(3, &words) && skip_file(4) && correct_and_mark() && payments() && refusals();
}

static void t_replaying_every_fact_rebuilds_both_slices(ctest_t *test) {
    size_t fact;
    CHECK(test, mixed_history());
    CHECK(test, g_logged > 45);
    CHECK_EQ_U64(test, g_refused, 3);
    for (fact = 0; fact < g_logged; fact++) invfx_fold(&g_replay, &g_log[fact]);
    CHECK_EQ_MEM(test, &g_replay.slice, sizeof g_replay.slice, &g_live.slice, sizeof g_live.slice);
    CHECK_EQ_MEM(test, &g_replay.texts, sizeof g_replay.texts, &g_live.texts, sizeof g_live.texts);
    CHECK_EQ_U64(test, g_live.slice.n_rejected, 3);
    CHECK_EQ_U64(test, g_live.texts.n_refused, 0);
}

static void t_the_history_ends_where_the_commands_left_it(ctest_t *test) {
    invoices_requests_t requests;
    CHECK(test, mixed_history());
    requests = invfx_requests(&g_live);
    CHECK_EQ_U64(test, invoices_state(&g_live.slice, 3), INVOICES_NOT_INVOICE);
    CHECK_EQ_U64(test, invoices_state(&g_live.slice, 4), INVOICES_SKIPPED);
    CHECK_EQ_U64(test, invoices_pay_state(&g_live.slice, &g_live.ledger, &requests, 1), INVOICES_PAY_PAID);
    CHECK_EQ_U64(test, invoices_pay_state(&g_live.slice, &g_live.ledger, &requests, 2), INVOICES_PAY_PAID);
    CHECK(test, invfx_is(invoices_text(&g_live.texts, 2, INVOICES_FIELD_SUPPLIER), invfx_supplier_cyrillic));
    CHECK(test, invfx_is(invoices_iban(&g_live.slice, 2), invfx_iban_other));
    CHECK(test, invfx_is(invoices_text(&g_live.texts, 1, INVOICES_FIELD_PERSON_NOTE), "owner card."));
    CHECK(test, invfx_is(invoices_text(&g_live.texts, 3, INVOICES_FIELD_PERSON_NOTE), "a second scan"));
    CHECK_EQ_U64(test, invoices_twin(&g_live.slice, &g_live.texts, 1), 0);
    CHECK_EQ_U64(test, g_live.slice.n_ibans, 2);
}

CTEST_SUITE("invoices_replay",
    {"replaying_every_fact_rebuilds_both_slices", t_replaying_every_fact_rebuilds_both_slices},
    {"the_history_ends_where_the_commands_left_it", t_the_history_ends_where_the_commands_left_it})
