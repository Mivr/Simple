#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

enum { BUDGET = 24000, EIK_BYTES = 16 };

static const char today_text[] = "2026-12-20";

static bool opened(void) {
    if (!vlb_reset()) return false;
    vlb_set_now(vlb_local(today_text, 9, 0));
    return vlb_seed_people();
}

static const char *eik_of(uint32_t group) {
    static char eik[EIK_BYTES];
    int written = snprintf(eik, sizeof eik, "2041%05u", (unsigned)group);
    return written == 9 ? eik : "204123454";
}

static bool invoices_in_groups(uint32_t count, uint32_t groups) {
    for (uint32_t position = 1; position <= count; position++) {
        if (vlb_invoice(position, eik_of(position % groups), "2026-11-02", 10000) != position) return false;
    }
    return true;
}

static const char *last_line(void) {
    return vlb_line(vlb_lines() - 1u);
}

static uint32_t first_id(void) {
    const char *line = vlb_line(1);
    return strncmp(line, "invoice ", 8) == 0 ? (uint32_t)strtoul(line + 8, NULL, 10) : 0u;
}

static uint32_t next_offset(void) {
    const char *found = strstr(vlb_text(), "call again with offset ");
    return found == NULL ? 0u : (uint32_t)strtoul(found + 23, NULL, 10);
}

static void t_the_unpaid_totals_follow_a_cut_page(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_UNPAID, NULL, NULL, 0);
    uint32_t offset;
    CHECK(test, opened() && invoices_in_groups(200, 1));
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK(test, vlb_text_bytes() <= BUDGET);
    CHECK_EQ_STR(test, vlb_line(0), "200 unpaid invoices.");
    CHECK_EQ_STR(test, last_line(), "Total unpaid: 20000.00 EUR in 200 invoices.");
    CHECK(test, vlb_has("To pay, by supplier and IBAN (1 group):\nSupplier 1 | EIK 204100000 | IBAN none | 200 invoices | "
                        "20000.00 EUR\n"));
    offset = next_offset();
    CHECK(test, offset > 0 && offset < 200);
    answered.offset = offset;
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK_EQ_U64(test, first_id(), offset + 1u);
    CHECK(test, !vlb_has("not shown"));
    CHECK_EQ_STR(test, last_line(), "Total unpaid: 20000.00 EUR in 200 invoices.");
}

static void t_more_than_thirty_groups_are_counted_not_shown(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_UNPAID, NULL, NULL, 0);
    CHECK(test, opened() && invoices_in_groups(40, 40));
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK(test, vlb_has("To pay, by supplier and IBAN (40 groups):\nSupplier 1 | EIK 204100001 |"));
    CHECK(test, vlb_has("\n10 more groups not shown.\nTotal unpaid: 4000.00 EUR in 40 invoices.\n"));
    CHECK(test, vlb_has("Supplier 30 | EIK 204100030 | IBAN none | 1 invoice | 100.00 EUR\n"));
    CHECK(test, !vlb_has("Supplier 31 | EIK 204100031 | IBAN none"));
}

static void t_duplicates_and_other_currencies_are_not_summed(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_UNPAID, NULL, NULL, 0);
    vlb_reading second;
    vlb_reading third;
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-02", 10000) == 1);
    CHECK(test, vlb_filler(2) == 2 && vlb_filler(3) == 3);
    second = vlb_reading_of(2, "204123454", "2026-11-03", 5000);
    second.number = "N1";
    third = vlb_reading_of(3, "175032867", "2026-11-04", 3000);
    third.currency = 840;
    CHECK(test, vlb_read(&second) && vlb_read(&third));
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK(test, vlb_has("| 100.00 EUR | due 2026-11-16 (none printed) (34 days overdue) | method not printed | IBAN none | "
                        "unpaid | possible duplicate of invoice 2\n"));
    CHECK(test, vlb_has("| 30.00 USD |"));
    CHECK_EQ_STR(test, last_line(),
                 "Total unpaid: 100.00 EUR in 1 invoice; 1 in other currencies not summed; 1 possible duplicate not "
                 "summed.");
}

static const char *named(uint8_t status, const char *from_date, const char *to_date, const char *supplier) {
    invoices_answered_list answered = vlb_list(status, from_date, to_date, 0);
    return vlb_listed(&answered, supplier);
}

static void t_the_header_names_the_filter(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, named(INVOICES_LIST_PAID, "2026-01-01", "2026-02-01", "Lemon"),
                 "No paid invoices from 2026-01-01 to 2026-02-01 of supplier \"Lemon\".\n");
    CHECK_EQ_STR(test, named(INVOICES_LIST_PROBLEMS, NULL, "2026-02-01", ""), "No invoices with problems to 2026-02-01.\n");
    CHECK_EQ_STR(test, named(INVOICES_LIST_ALL, NULL, NULL, ""), "No files.\n");
    CHECK_EQ_STR(test, named(INVOICES_LIST_UNPAID, NULL, NULL, ""), "No unpaid invoices.\n");
    CHECK(test, vlb_filler(1) == 1);
    named(INVOICES_LIST_ALL, NULL, NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "1 file.");
}

static void t_paid_invoices_are_totalled(ctest_t *test) {
    vlb_reading first;
    vlb_reading second;
    CHECK(test, opened() && vlb_filler(1) == 1 && vlb_filler(2) == 2);
    first = vlb_reading_of(1, "204123454", "2026-11-02", 10050);
    first.flags = INVOICES_FLAG_PRINTED_PAID;
    second = vlb_reading_of(2, "204123454", "2026-11-03", 195);
    second.currency = MONEY_INVOICES_CURRENCY_BGN;
    second.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK(test, vlb_read(&first) && vlb_read(&second) && vlb_invoice(3, "204123454", "2026-11-04", 700) == 3);
    named(INVOICES_LIST_PAID, NULL, NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "2 paid invoices.");
    CHECK(test, vlb_has("| 1.95 BGN (1.00 EUR) | due 2026-11-17 (none printed) | method not printed | IBAN none | paid on the document\n"));
    CHECK_EQ_STR(test, last_line(), "Total paid: 101.50 EUR in 2 invoices.");
    CHECK_EQ_STR(test, named(INVOICES_LIST_UNPAID, NULL, NULL, "204123454") == NULL ? "" : vlb_line(0),
                 "1 unpaid invoice of supplier \"204123454\".");
}

static void t_a_credit_note_has_nothing_to_pay(ctest_t *test) {
    vlb_reading note;
    CHECK(test, opened() && vlb_filler(1) == 1);
    note = vlb_reading_of(1, "204123454", "2026-11-02", -1250);
    note.kind = INVOICES_KIND_CREDIT_NOTE;
    CHECK(test, vlb_read(&note));
    named(INVOICES_LIST_ALL, NULL, NULL, "");
    CHECK_EQ_STR(test, vlb_line(1),
                 "invoice 1 | 2026-11-02 | Supplier 1 | EIK 204123454 | no N1 | -12.50 EUR | due 2026-11-16 (none printed) | "
                 "method not printed | IBAN none | credit note, nothing to pay");
    CHECK_EQ_STR(test, named(INVOICES_LIST_UNPAID, NULL, NULL, ""), "No unpaid invoices.\n");
}

static bool bulk_files(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (vlb_filler(0x20000000u + vlb_invoices()->n_records) == 0u) return false;
    }
    return true;
}

static void t_the_nearly_full_warning_starts_below_a_tenth(ctest_t *test) {
    money_invoices_space space;
    char expected[256];
    CHECK(test, opened() && bulk_files(7372));
    CHECK_EQ_STR(test, named(INVOICES_LIST_UNPAID, NULL, NULL, ""), "No unpaid invoices.\n");
    CHECK(test, bulk_files(1) && money_invoices_space_of(vlb_invoices(), &space));
    (void)snprintf(expected, sizeof expected,
                   "No unpaid invoices.\nWarning: the invoice list is nearly full: room for 819 more files, 1024 IBANs and "
                   "%u bytes of text.\n",
                   (unsigned)space.text_free);
    CHECK_EQ_STR(test, named(INVOICES_LIST_UNPAID, NULL, NULL, ""), expected);
}

CTEST_SUITE("view_list_list",
            {"the_unpaid_totals_follow_a_cut_page", t_the_unpaid_totals_follow_a_cut_page},
            {"more_than_thirty_groups_are_counted_not_shown", t_more_than_thirty_groups_are_counted_not_shown},
            {"duplicates_and_other_currencies_are_not_summed", t_duplicates_and_other_currencies_are_not_summed},
            {"the_header_names_the_filter", t_the_header_names_the_filter},
            {"paid_invoices_are_totalled", t_paid_invoices_are_totalled},
            {"a_credit_note_has_nothing_to_pay", t_a_credit_note_has_nothing_to_pay},
            {"the_nearly_full_warning_starts_below_a_tenth", t_the_nearly_full_warning_starts_below_a_tenth})
