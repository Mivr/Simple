#include <string.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "tools/dump/new/golden/money_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

enum { MONEY_SELECTORS = 32, MONEY_PRINTABLE = 17 };

typedef struct money_tally {
    size_t money;
    size_t classed;
    size_t printable;
    size_t printed;
} money_tally;

static bool has_line(const char *line) {
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (strcmp(dumpkit_new_line(index), line) == 0) return true;
    }
    return false;
}

static bool dumped_money(void) {
    dump_new_report report;
    return dumpkit_prepare_money() && dumpkit_dump_new(&report) == DUMP_NEW_OK;
}

static void t_old_and_new_dumps_equal_for_money(ctest_t *test) {
    size_t difference;
    CHECK(test, dumped_money());
    difference = dumpkit_first_difference(golden_money_dump, golden_money_dump_len);
    if (difference != dumpkit_no_difference()) {
        CHECK_EQ_STR(test, dumpkit_new_line(difference), dumpkit_golden_line(golden_money_dump, golden_money_dump_len, difference));
    }
    CHECK_EQ_U64(test, dumpkit_new_count(), dumpkit_golden_count(golden_money_dump, golden_money_dump_len));
    CHECK_EQ_U64(test, dumpkit_initial_equal_count(), dumpkit_initial_count());
}

static void t_sales_cash_and_pos_lines_are_pinned(ctest_t *test) {
    CHECK(test, dumped_money());
    CHECK(test, has_line("money.sales_hour night=20787 register=0 hour=2 receipts=1 cents=7700"));
    CHECK(test, has_line("money.sales_counts nights=2 kept=3 taken_up_to=1796100000 frozen_up_to=0 rejected=1"));
    CHECK(test, has_line("cash.void entry=1 voided_by=4 voided=1796090000 replaced_by=0 flags=0 reason=\"typed twice\""));
    CHECK(test, has_line("cash.entry id=3 night=20787 amount=990 recorded_by=3 recorded=1796041800 import_key=0 direction=2 kind=2 "
                         "category=2 till=0 flags=0 counterparty=\"Supplier Two\" note=\"\""));
    CHECK(test, has_line("pos.item key=2 pos_id=502 price=380 tax_group=2 unit=1 group_1=3 group_2=0 group_3=0 group_4=0 "
                         "n_groups=1 status=0 forbid=0 flags=16 last=0 inv=\"ITEM-0001\" name=\"Caf\\xc3\\xa9 cr\\xc3\\xa8me\""));
}

static void t_bank_and_invoice_lines_are_pinned(ctest_t *test) {
    CHECK(test, dumped_money());
    CHECK(test, has_line("bank.request_counts requests=3 rejected=1 refused=0"));
    CHECK(test, has_line("bank.txn id=b7000000000000000000000000000002 created=1796000120 amount=-1200 balance_after=98800 "
                         "wallet=77 subtype=12 type=2 text=\"rent\""));
    CHECK(test, has_line("invoices.counts records=4 ibans=1 rejected=1 texts_refused=0"));
    CHECK_EQ_U64(test, dumpkit_count_prefix("invoices.record id=4 "), 1);
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (strncmp(dumpkit_new_line(index), "invoices.record id=4 ", 21) != 0) continue;
        CHECK(test, strstr(dumpkit_new_line(index), " pending=8 ") != NULL);
        CHECK(test, strstr(dumpkit_new_line(index), " iban=\"\" ") != NULL);
    }
}

static void t_books_and_month_end_lines_are_pinned(ctest_t *test) {
    CHECK(test, dumped_money());
    CHECK(test, has_line("books.member match=1 index=2 kind=5 reason=1 undocumented=0 ref=0 night=20777 payee=0 decided_by=3 "
                         "amount=0 flags=0"));
    CHECK(test, has_line("books.recon_counts matches=3 members=5 rejected=1 refused=0 months=1"));
    CHECK(test, has_line("books.fiscal_counts devices=1 reports=2 rejected=1"));
    CHECK(test, has_line("monthend.mark month=20727 item=9 subject=0 report=0 action=1 person=3 decided=1796000000 note=\"sent\""));
    CHECK(test, has_line("monthend.class eik=\"100000001\" class=3 person=3"));
}

static bool count_money(void *context, const dump_new_selector *selector) {
    money_tally *found = context;
    const dump_new_row *row = dump_new_row_of(selector->declared->name);
    if (selector->system != CLUB_MONEY) return true;
    found->money++;
    if (row == NULL) return true;
    found->classed++;
    if (row->kind == DUMP_NEW_STARTING_EMPTY) return true;
    found->printable++;
    if (row->printed != NULL && dumpkit_count_prefix(row->printed) > 0) found->printed++;
    return true;
}

static void t_every_money_selector_is_classified_and_has_a_printer(ctest_t *test) {
    money_tally found = {0, 0, 0, 0};
    CHECK(test, dumped_money());
    CHECK(test, dump_new_walk(dumpkit_replay(), &club_application, count_money, &found));
    CHECK_EQ_U64(test, found.money, MONEY_SELECTORS);
    CHECK_EQ_U64(test, found.classed, found.money);
    CHECK_EQ_U64(test, found.printable, MONEY_PRINTABLE);
    CHECK_EQ_U64(test, found.printed, found.printable);
}

static void t_without_a_money_printer_the_dump_stops(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_money());
    dumpkit_set_money_printer(false);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_ARG);
    dumpkit_set_money_printer(true);
}

CTEST_SUITE("dump_new_money", {"old_and_new_dumps_equal_for_money", t_old_and_new_dumps_equal_for_money},
            {"sales_cash_and_pos_lines_are_pinned", t_sales_cash_and_pos_lines_are_pinned},
            {"bank_and_invoice_lines_are_pinned", t_bank_and_invoice_lines_are_pinned},
            {"books_and_month_end_lines_are_pinned", t_books_and_month_end_lines_are_pinned},
            {"every_money_selector_is_classified_and_has_a_printer",
             t_every_money_selector_is_classified_and_has_a_printer},
            {"without_a_money_printer_the_dump_stops", t_without_a_money_printer_the_dump_stops})
