#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static const monthcheck_bank *bank(void) {
    return &world_now()->mine.bank;
}

static const monthcheck_months *months(void) {
    return &world_now()->mine.months;
}

static books_monthend_marked marked(uint8_t item, uint8_t action, uint8_t subject, uint8_t report) {
    books_monthend_marked fact = {.month_day = world_day("2026-11-01"), .item = item, .action = action,
                                  .subject = subject, .report = report, .person = WORLD_PERSON};
    if (action != BOOKS_MARK_WITHDRAW) memcpy(fact.note, "checked", 7);
    return fact;
}

static bool mark_kept(const books_monthend_marked *fact) {
    uint32_t rejected = months()->n_rejected;
    world_time(world_utc("2026-12-04", WORLD_NOON));
    return world_fold(WORLD_TO_MINE, BOOKS_MONTHEND_MARKED, fact, sizeof *fact) && months()->n_rejected == rejected;
}

static bool void_fact(uint8_t what, uint32_t target, uint8_t reason) {
    books_bankbook_voided fact = {.target = target, .what = what, .reason = reason, .person = WORLD_PERSON};
    return world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_VOIDED, &fact, sizeof fact);
}

static void t_an_account_is_numbered_in_order_and_set_again(ctest_t *test) {
    books_bankbook_account_set fact = {.account = 3, .currency = WORLD_EUR, .opened_day = 20000};
    world_reset();
    CHECK(test, world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_ACCOUNT_SET, &fact, sizeof fact));
    CHECK_EQ_U64(test, bank()->n_accounts, 0);
    CHECK_EQ_U64(test, bank()->n_rejected, 1);
    CHECK_EQ_U64(test, world_account("2026-10-01", NULL), 1);
    fact.account = 1;
    fact.closed_day = world_day("2026-12-31");
    CHECK(test, world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_ACCOUNT_SET, &fact, sizeof fact));
    CHECK_EQ_U64(test, bank()->n_accounts, 1);
    CHECK_EQ_I64(test, bank()->accounts[0].closed_day, world_day("2026-12-31"));
    CHECK_EQ_I64(test, bank()->accounts[0].opened_day, 20000);
}

static void t_a_statement_set_again_changes_only_its_file(ctest_t *test) {
    books_bankbook_statement_set fact = {.statement = 1, .account = 1, .file = 44, .opening_cents = 9};
    world_reset();
    CHECK_EQ_U64(test, world_statement(&(world_statement_spec){.account = 1, .from = "2026-11-01",
                                                               .to = "2026-11-30", .file = 3}),
                 1);
    CHECK(test, world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_STATEMENT_SET, &fact, sizeof fact));
    CHECK_EQ_U64(test, bank()->statements[0].file, 44);
    CHECK_EQ_I64(test, bank()->statements[0].opening_cents, 0);
    CHECK_EQ_I64(test, bank()->statements[0].to_day, world_day("2026-11-30"));
    fact.statement = 3;
    CHECK(test, world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_STATEMENT_SET, &fact, sizeof fact));
    CHECK_EQ_U64(test, bank()->n_statements, 1);
    CHECK_EQ_U64(test, bank()->n_rejected, 1);
}

static void t_a_line_is_kept_once_and_a_gap_is_refused(ctest_t *test) {
    books_bankbook_line_set fact = {.line = 1, .account = 1, .amount_cents = 77};
    world_reset();
    CHECK_EQ_U64(test, world_line(1, 1, "2026-11-05", -500), 1);
    CHECK(test, world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_LINE_SET, &fact, sizeof fact));
    CHECK_EQ_I64(test, bank()->lines[0].amount_cents, -500);
    CHECK_EQ_U64(test, bank()->n_rejected, 0);
    fact.line = 3;
    CHECK(test, world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_LINE_SET, &fact, sizeof fact));
    fact.line = 0;
    CHECK(test, world_fold(WORLD_TO_MINE, BOOKS_BANKBOOK_LINE_SET, &fact, sizeof fact));
    CHECK_EQ_U64(test, bank()->n_lines, 1);
    CHECK_EQ_U64(test, bank()->n_rejected, 2);
}

static void t_a_voided_statement_voids_its_lines_and_keeps_the_first_reason(ctest_t *test) {
    world_reset();
    CHECK_EQ_U64(test, world_statement(&(world_statement_spec){.account = 1, .from = "2026-11-01",
                                                               .to = "2026-11-30", .file = 3}),
                 1);
    CHECK_EQ_U64(test, world_line(1, 1, "2026-11-05", -500), 1);
    CHECK_EQ_U64(test, world_line(1, 1, "2026-11-06", -600), 2);
    CHECK_EQ_U64(test, world_line(1, 0, "2026-11-07", -700), 3);
    CHECK(test, void_fact(BOOKS_VOID_LINE, 2, BOOKS_VOID_DUPLICATE));
    CHECK(test, void_fact(BOOKS_VOID_STATEMENT, 1, BOOKS_VOID_WRONG_IMPORT));
    CHECK(test, void_fact(BOOKS_VOID_LINE, 9, BOOKS_VOID_OTHER));
    CHECK_EQ_U64(test, bank()->statements[0].void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bank()->lines[0].void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bank()->lines[1].void_reason, BOOKS_VOID_DUPLICATE);
    CHECK_EQ_U64(test, bank()->lines[2].void_reason, 0);
}

static void t_a_mark_must_fit_its_item_subject_report_and_note(ctest_t *test) {
    books_monthend_marked fact;
    world_reset();
    fact = marked(BOOKS_ITEM_STATEMENTS, BOOKS_MARK_CONFIRM, 0, 0);
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_WAIVE, 0, 0);
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WAIVE, 1, 0);
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_STATEMENTS, BOOKS_MARK_WAIVE, 1, BOOKS_REPORT_VAT);
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_FISCAL, BOOKS_MARK_WAIVE, BOOKS_DEVICES_MAX + 1u, 0);
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_FISCAL, BOOKS_MARK_WAIVE, 0, BOOKS_REPORT_VAT);
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_FISCAL, BOOKS_MARK_WAIVE, 2, BOOKS_REPORT_VAT);
    CHECK(test, mark_kept(&fact));
    fact.note[0] = '\0';
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WITHDRAW, 0, 0);
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, 0, 0);
    fact.note[3] = 0x07;
    CHECK(test, !mark_kept(&fact));
    CHECK_EQ_U64(test, months()->n_marks, 1);
    CHECK_EQ_U64(test, months()->n_rejected, 9);
}

static void t_a_mark_for_a_later_month_or_without_a_person_is_refused(ctest_t *test) {
    books_monthend_marked fact;
    world_reset();
    fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WAIVE, 0, 0);
    fact.month_day = world_day("2027-01-01");
    CHECK(test, !mark_kept(&fact));
    fact.month_day = world_day("2026-11-02");
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WAIVE, 0, 0);
    fact.person = 0;
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WAIVE, 0, 0);
    fact.reserved2 = 1;
    CHECK(test, !mark_kept(&fact));
    fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WAIVE, 0, 0);
    fact.month_day = world_day("2026-12-01");
    CHECK(test, mark_kept(&fact));
    CHECK_EQ_U64(test, months()->n_marks, 1);
}

static void t_a_mark_replaces_the_mark_of_its_key_and_withdraws_it(ctest_t *test) {
    books_monthend_marked fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WAIVE, 0, 0);
    monthcheck_mark key = {.month_day = world_day("2026-11-01"), .item = BOOKS_ITEM_CASH};
    world_reset();
    CHECK(test, mark_kept(&fact));
    CHECK(test, monthcheck_mark_of(months(), &key) != NULL);
    fact = marked(BOOKS_ITEM_CASH, BOOKS_MARK_WITHDRAW, 0, 0);
    CHECK(test, mark_kept(&fact));
    CHECK_EQ_U64(test, months()->n_marks, 1);
    CHECK(test, monthcheck_mark_of(months(), &key) == NULL);
    CHECK(test, monthcheck_mark_of(NULL, &key) == NULL);
    CHECK(test, monthcheck_mark_of(months(), NULL) == NULL);
}

static void t_a_month_closes_once_and_reopens_only_when_closed(ctest_t *test) {
    const monthcheck_month *month;
    world_reset();
    CHECK(test, !world_reopen("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, !world_close("2026-11-01", world_utc("2026-12-10", WORLD_NOON)));
    CHECK(test, world_reopen("2026-11-01", world_utc("2026-12-11", WORLD_NOON)));
    CHECK(test, world_reopen("2026-11-01", world_utc("2026-12-11", WORLD_NOON)));
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-12", WORLD_NOON)));
    month = monthcheck_month_of(months(), world_day("2026-11-01"));
    CHECK(test, month != NULL);
    if (month == NULL) return;
    CHECK_EQ_U64(test, month->closes, 2);
    CHECK_EQ_U64(test, month->reopens, 1);
    CHECK_EQ_I64(test, month->closed_s, world_utc("2026-12-12", WORLD_NOON));
    CHECK_EQ_U64(test, months()->n_rejected, 2);
    CHECK(test, !world_close("2027-01-01", world_utc("2026-12-12", WORLD_NOON)));
    CHECK(test, monthcheck_month_of(months(), world_day("2026-10-01")) == NULL);
}

static void t_month_indexes_cover_the_years_2000_to_2099(ctest_t *test) {
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("2000-01-01")), 0);
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("2026-11-01")), 322);
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("2099-12-01")), MONTHCHECK_MONTHS - 1);
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("2099-12-02")), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("1999-12-01")), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(BOOKS_DAY_MAX + 1), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(INT32_MIN), -1);
}

CTEST_SUITE("monthcheck_fold",
            {"an_account_is_numbered_in_order_and_set_again", t_an_account_is_numbered_in_order_and_set_again},
            {"a_statement_set_again_changes_only_its_file", t_a_statement_set_again_changes_only_its_file},
            {"a_line_is_kept_once_and_a_gap_is_refused", t_a_line_is_kept_once_and_a_gap_is_refused},
            {"a_voided_statement_voids_its_lines_and_keeps_the_first_reason",
             t_a_voided_statement_voids_its_lines_and_keeps_the_first_reason},
            {"a_mark_must_fit_its_item_subject_report_and_note", t_a_mark_must_fit_its_item_subject_report_and_note},
            {"a_mark_for_a_later_month_or_without_a_person_is_refused",
             t_a_mark_for_a_later_month_or_without_a_person_is_refused},
            {"a_mark_replaces_the_mark_of_its_key_and_withdraws_it",
             t_a_mark_replaces_the_mark_of_its_key_and_withdraws_it},
            {"a_month_closes_once_and_reopens_only_when_closed", t_a_month_closes_once_and_reopens_only_when_closed},
            {"month_indexes_cover_the_years_2000_to_2099", t_month_indexes_cover_the_years_2000_to_2099})
