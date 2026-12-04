#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

enum { BUDGET = 24000 };

static bool opened(const char *date, int32_t hour) {
    if (!vlb_reset()) return false;
    vlb_set_now(vlb_local(date, hour, 0));
    return vlb_seed_people();
}

static uint32_t cash_invoice(void) {
    vlb_reading reading;
    uint32_t invoice = vlb_filler(1);
    reading = vlb_reading_of(invoice, "175032867", "2026-11-20", 4530);
    reading.method = INVOICES_METHOD_CASH;
    reading.note = "two pages";
    return vlb_read(&reading) ? invoice : 0u;
}

static const char *show(uint32_t invoice) {
    invoices_answered_list answered = vlb_get_invoice(invoice);
    return vlb_ok(&answered);
}

static void t_a_file_found_by_md5_shows_two_lines(ctest_t *test) {
    invoices_answered_list found = vlb_get_md5(1, 1);
    invoices_answered_list lost = vlb_get_md5(0, 15);
    CHECK(test, opened("2026-12-01", 10) && vlb_filler(1) == 1);
    CHECK_EQ_STR(test, vlb_ok(&found),
                 "Invoice 1: waiting to be read.\nFile: inbox/filler_1.pdf | Drive file 1Fill00000001 "
                 "(https://drive.google.com/file/d/1Fill00000001/view) | pdf | 1001 bytes | md5 "
                 "00000000000000000000000000000001 | modified unknown | found 2026-12-01 10:00\n");
    CHECK_EQ_STR(test, vlb_ok(&lost), "No invoice has md5 0000000000000000000000000000000f.\n");
}

static void t_each_request_status_is_shown(ctest_t *test) {
    uint32_t request;
    CHECK(test, opened("2026-12-01", 10) && vlb_invoice(1, "204123454", "2026-11-20", 4530) == 1);
    request = vlb_request(MONEY_BANK_REQUESTED);
    CHECK(test, vlb_pay(1, INVOICES_PAID_BY_REQUEST, request, NULL));
    show(1);
    CHECK(test, vlb_starts("Invoice 1: read; payment requested (request 1), due 2026-12-04 (none printed).\n"));
    CHECK(test, vlb_has("\nPayment request 1: requested.\n"));
    CHECK(test, vlb_set_request(request, MONEY_BANK_CANCELLED));
    show(1);
    CHECK(test, vlb_starts("Invoice 1: read; unpaid; request 1 was cancelled, due 2026-12-04 (none printed).\n"));
    CHECK(test, vlb_has("\nPayment request 1: cancelled.\n"));
    request = vlb_request(MONEY_BANK_PAID);
    CHECK(test, vlb_pay(1, INVOICES_PAID_BY_REQUEST, request, NULL));
    show(1);
    CHECK(test, vlb_starts("Invoice 1: read; paid by bank (request 2), due 2026-12-04 (none printed).\n"));
}

static void t_a_voided_cash_link_is_shown_dead(ctest_t *test) {
    vlb_cash_entry lemon = {.night = 0, .cents = 4530, .direction = LEDGER_SHARED_OUT, .kind = LEDGER_SHARED_KIND_EXPENSE,
                            .counterparty = "Lemon Stall"};
    lemon.night = vlb_day("2026-11-20");
    CHECK(test, opened("2026-12-01", 10) && cash_invoice() == 1);
    CHECK(test, vlb_cash(&lemon) == 1 && vlb_pay(1, INVOICES_PAID_BY_LEDGER, 1, NULL) && vlb_void_cash(1));
    show(1);
    CHECK(test, vlb_starts("Invoice 1: read; unpaid; cash entry 1 was voided, due 2026-12-04 (none printed).\n"));
    CHECK(test, vlb_has("\nCash entry 1: out 45.30 EUR on 2026-11-20 | Lemon Stall | VOIDED; it pays invoices 1.\n"
                        "No cash entry of 45.30 EUR found near the invoice date.\nReader note: two pages\n"));
}

static void t_corrections_flags_and_notes_are_marked(ctest_t *test) {
    vlb_reading reading;
    vlb_correction correction = {.invoice = 1, .person = VLB_VERA, .fields = 1u << 11, .gross_cents = 1300};
    CHECK(test, opened("2026-12-01", 10) && vlb_filler(1) == 1);
    reading = vlb_reading_of(1, NULL, "", 1200);
    reading.currency = MONEY_INVOICES_CURRENCY_BGN;
    reading.confidence[11] = 40;
    reading.confidence[12] = 88;
    reading.review = (uint16_t)((1u << 12) | (1u << 11));
    reading.flags = INVOICES_FLAG_CLAUDE;
    CHECK(test, vlb_read(&reading) && vlb_correct(&correction) && vlb_pay(1, INVOICES_PAID_ELSEWHERE, 0, "owner's card"));
    show(1);
    CHECK(test, vlb_has("\ngross: 13.00 BGN (6.65 EUR) (corrected)\ncurrency: BGN (confidence 88%) NEEDS CHECK\n"));
    CHECK(test, vlb_has("\npaid_on_document: no\nRead by local models and Claude.\nCorrected by "
                        "\xD0\x92\xD0\xB5\xD1\x80\xD0\xB0 \xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB0 2026-12-01 10:00.\n"));
    CHECK(test, vlb_starts("Invoice 1: read; paid elsewhere: owner's card, due unknown.\n"));
    CHECK(test, vlb_has("\nNote: owner's card\n"));
    CHECK(test, vlb_has("Check: the reader asks a person to check currency;"));
}

static void t_a_marked_file_shows_its_note(ctest_t *test) {
    CHECK(test, opened("2026-12-01", 10) && vlb_filler(1) == 1 && vlb_mark(1, VLB_UNKNOWN, "a statement"));
    show(1);
    CHECK(test, vlb_starts("Invoice 1: not an invoice, marked by person 9 2026-12-01 10:00: a statement.\n"));
    CHECK(test, vlb_has("\nNote: a statement\n"));
    CHECK_EQ_U64(test, vlb_lines(), 3);
}

static const char *cash_text(const char *date, int32_t cents, const char *counterparty) {
    static const uint8_t kinds[2] = {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE};
    vlb_cash_entry entry = {.night = vlb_day(date), .cents = cents, .direction = kinds[0], .kind = kinds[1],
                            .counterparty = counterparty};
    return vlb_cash(&entry) == 0u ? "(no entry)" : counterparty;
}

static void t_cash_candidates_are_listed_nearest_first(ctest_t *test) {
    CHECK(test, opened("2026-12-01", 10) && cash_invoice() == 1);
    CHECK(test, strcmp(cash_text("2026-11-25", 4530, "Far"), "Far") == 0);
    CHECK(test, strcmp(cash_text("2026-11-21", 4530, "Near"), "Near") == 0);
    CHECK(test, strcmp(cash_text("2026-11-21", 4531, "Other amount"), "Other amount") == 0);
    show(1);
    CHECK(test, vlb_has("\nPossible cash entries: entry 2 (out 45.30 EUR on 2026-11-21, Near), entry 1 (out 45.30 EUR on "
                        "2026-11-25, Far)\n"));
}

static void t_due_texts_count_overdue_days_only_when_unpaid(ctest_t *test) {
    vlb_reading reading;
    CHECK(test, opened("2026-12-01", 10));
    for (uint32_t invoice = 1; invoice <= 3u; invoice++) {
        const char *issued = invoice == 2u ? "2026-11-17" : "2026-11-16";
        const char *due = invoice == 1u ? "2026-11-30" : (invoice == 2u ? "2026-12-01" : "2026-11-29");
        CHECK(test, vlb_filler(invoice) == invoice);
        reading = vlb_reading_of(invoice, "204123454", issued, 1000);
        reading.due_day = vlb_day(due);
        CHECK(test, vlb_read(&reading));
    }
    CHECK(test, vlb_filler(4) == 4 && vlb_request(MONEY_BANK_REQUESTED) == 1u && vlb_pay(3, INVOICES_PAID_BY_REQUEST, 1, NULL));
    show(1);
    CHECK(test, vlb_has("; unpaid, due 2026-11-30 (1 day overdue).\n"));
    show(2);
    CHECK(test, vlb_has("; unpaid, due 2026-12-01.\n"));
    show(3);
    CHECK(test, vlb_has("; payment requested (request 1), due 2026-11-29.\n"));
    show(4);
    CHECK_EQ_STR(test, vlb_line(0), "Invoice 4: waiting to be read.");
}

static void t_amount_texts_name_what_was_not_read(ctest_t *test) {
    vlb_reading first;
    vlb_reading second;
    invoices_answered_list all = vlb_list(INVOICES_LIST_ALL, NULL, NULL, 0);
    CHECK(test, opened("2026-12-01", 10) && vlb_filler(1) == 1 && vlb_filler(2) == 2);
    first = vlb_reading_of(1, NULL, "", 1200);
    first.currency = 0;
    first.net_cents = -350;
    second = vlb_reading_of(2, NULL, "", 0);
    CHECK(test, vlb_read(&first) && vlb_read(&second));
    CHECK(test, strstr(show(1), "\nnet: -3.50 (currency not read)\n") != NULL);
    vlb_ok(&all);
    CHECK(test, vlb_has("| 12.00 (currency not read) |") && vlb_has("| gross not read |"));
    CHECK(test, vlb_text_bytes() <= BUDGET);
}

CTEST_SUITE("view_list_get",
            {"a_file_found_by_md5_shows_two_lines", t_a_file_found_by_md5_shows_two_lines},
            {"each_request_status_is_shown", t_each_request_status_is_shown},
            {"a_voided_cash_link_is_shown_dead", t_a_voided_cash_link_is_shown_dead},
            {"corrections_flags_and_notes_are_marked", t_corrections_flags_and_notes_are_marked},
            {"a_marked_file_shows_its_note", t_a_marked_file_shows_its_note},
            {"cash_candidates_are_listed_nearest_first", t_cash_candidates_are_listed_nearest_first},
            {"due_texts_count_overdue_days_only_when_unpaid", t_due_texts_count_overdue_days_only_when_unpaid},
            {"amount_texts_name_what_was_not_read", t_amount_texts_name_what_was_not_read})
