#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"

typedef struct words_row {
    uint8_t refusal;
    uint8_t item_kind;
    uint8_t reason;
    uint8_t reopens;
    uint32_t subject;
    uint32_t match;
    const char *month;
    const char *match_month;
    int64_t amount_cents;
    int64_t money_cents;
    int64_t explained_cents;
    const char *text;
} words_row;

static const words_row refusals[] = {
    {.refusal = PLANNER_FAIL_CLOSED, .month = "2026-10-01", .text = "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n"},
    {.refusal = PLANNER_FAIL_HELD, .item_kind = BOOKS_MEMBER_LINE, .subject = 5, .match = 1,
     .text = "Refused: line 5 is already matched (match 1); nothing changed.\n"},
    {.refusal = PLANNER_FAIL_VOIDED, .item_kind = BOOKS_MEMBER_LINE, .subject = 6,
     .text = "Refused: line 6 is voided; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_UNUSABLE, .item_kind = BOOKS_MEMBER_INVOICE, .subject = 1,
     .text = "Refused: invoice 1 cannot take money (not read, a proforma, or no euro amount); nothing changed.\n"},
    {.refusal = PLANNER_FAIL_CANCELLED, .item_kind = BOOKS_MEMBER_REQUEST, .subject = 1,
     .text = "Refused: request 1 is cancelled; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_OVER, .item_kind = BOOKS_MEMBER_LINE, .subject = 2, .amount_cents = 3000,
     .text = "Refused: line 2 has only 30.00 EUR open; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_SIGN, .item_kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_FEE,
     .text = "Refused: reason fee has the wrong sign for this match; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_SPAN, .item_kind = BOOKS_MEMBER_LINE, .subject = 2, .month = "2026-11-04", .match_month = "2026-12-01",
     .text = "Refused: line 2 is of 2026-11, not of the match's month 2026-12 or the next; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_NIGHT, .item_kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_CARD_INCOME,
     .text = "Refused: reason card_income needs night; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_PAYEE, .item_kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_UNDOCUMENTED,
     .text = "Refused: reason undocumented needs payee; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_NOTE, .item_kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OTHER,
     .text = "Refused: reason other needs note; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_UNUSABLE, .item_kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_COUNT_DIFFERENCE,
     .text = "Refused: reason count_difference cannot take money (voided, not read, a proforma, no euro amount, or a "
             "cancelled request); nothing changed.\n"},
    {.refusal = PLANNER_FAIL_UNBALANCED, .money_cents = -2000, .explained_cents = 1500,
     .text = "Refused: the match does not balance: money -20.00 EUR, explained 15.00 EUR, difference -5.00 EUR. "
             "Give amounts, add a reason, or add the missing item. Nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_FULL,
     .text = "Refused: the matches are full (16384 matches, 40960 items, or 255 matches on one item); nothing changed.\n"},
    {.refusal = PLANNER_FAIL_NOT_RECORDED, .text = "Not matched: the change could not be recorded.\n"},
};

static const words_row rejections[] = {
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_UNKNOWN, .match = 3, .text = "Refused: match 3 is not known; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_UNKNOWN, .match = 3, .item_kind = BOOKS_MEMBER_LINE, .subject = 2,
     .text = "Refused: match 3 or line 2 is not known; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_DISSOLVED, .match = 3, .text = "Refused: match 3 is dissolved; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_MATCH_FULL, .match = 3,
     .text = "Refused: match 3 already holds 32 items; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_CLOSED, .month = "2026-10-01",
     .text = "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_TWICE, .item_kind = BOOKS_MEMBER_LINE, .subject = 2, .match = 4,
     .text = "Refused: line 2 is already in match 4; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_NOT_USABLE, .item_kind = BOOKS_MEMBER_LINE, .subject = 2,
     .text = "Refused: line 2 cannot take money (voided, not read, a proforma, no euro amount, or a cancelled request); "
             "nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_SIGN, .item_kind = BOOKS_MEMBER_CASH, .subject = 1,
     .text = "Refused: cash entry 1 has the wrong sign for this match; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_OVER, .item_kind = BOOKS_MEMBER_LINE, .subject = 2, .amount_cents = 3000,
     .text = "Refused: line 2 has only 30.00 EUR open; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_SPAN, .item_kind = BOOKS_MEMBER_LINE, .subject = 2, .month = "2026-11-04",
     .match_month = "2026-12-01",
     .text = "Refused: line 2 is of 2026-11, not of the match's month 2026-12 or the next; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_BAD_FIELD,
     .text = "Refused: the match is not valid (a field outside its limits); nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_TEXTS_FULL, .text = "Refused: the text store of the matches is full; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_TEXT_ORDER, .text = "Refused: a text part came out of order; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_TEXT_DONE,
     .text = "Refused: the text is already complete with other content; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = BOOKS_RECON_REJECT_NO_MONEY,
     .text = "Refused: a match starts with a bank line or a cash entry; nothing changed.\n"},
    {.refusal = PLANNER_FAIL_REJECTED, .reopens = 99, .text = "Refused: the change is not valid (reason 99); nothing changed.\n"},
};

static books_answered refused(const words_row *row) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_REFUSED);
    answered.refusal = row->refusal;
    answered.item_kind = row->item_kind;
    answered.reason = row->reason;
    answered.reopens = row->reopens;
    answered.subject = row->subject;
    answered.match = row->match;
    answered.month_day = vm_day(row->month);
    answered.from_day = vm_day(row->match_month);
    answered.amount_cents = row->amount_cents;
    answered.money_cents = row->money_cents;
    answered.explained_cents = row->explained_cents;
    return answered;
}

static void t_every_planner_refusal_prints_its_old_text(ctest_t *test) {
    CHECK(test, vm_open());
    for (size_t place = 0; place < sizeof refusals / sizeof refusals[0]; place++) {
        books_answered answered = refused(&refusals[place]);
        CHECK_EQ_STR(test, vm_says(&answered), refusals[place].text);
    }
}

static void t_every_recon_rejection_prints_its_old_text(ctest_t *test) {
    CHECK(test, vm_open());
    for (size_t place = 0; place < sizeof rejections / sizeof rejections[0]; place++) {
        books_answered answered = refused(&rejections[place]);
        CHECK_EQ_STR(test, vm_says(&answered), rejections[place].text);
    }
}

static void t_an_incomplete_match_says_what_it_holds(ctest_t *test) {
    recon_member given = {.ref = 1, .kind = BOOKS_MEMBER_LINE};
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_REFUSED);
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    CHECK(test, vm_open() && vm_account(&main_account) == 1);
    answered.refusal = PLANNER_FAIL_INCOMPLETE;
    answered.count = 2;
    answered.match = vm_match_of(&given, 1);
    CHECK_EQ_STR(test, vm_says(&answered),
                 "Not matched completely: match 1 holds 1 of 2 members and does not balance; dissolve it with unmatch "
                 "and match again.\n");
}

static void t_a_failed_each_match_says_how_far_it_got(ctest_t *test) {
    books_answered answered = refused(&refusals[sizeof refusals / sizeof refusals[0] - 1u]);
    CHECK(test, vm_open());
    answered.status = 1;
    answered.added = 1;
    answered.offset = 1;
    answered.count = 3;
    CHECK_EQ_STR(test, vm_says(&answered), "Made 1 of 3 matches; then: Not matched: the change could not be recorded.\n");
}

static void t_a_failed_unmatch_or_void_says_it_was_not_recorded(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_UNMATCH, BOOKS_OUTCOME_REFUSED);
    CHECK(test, vm_open());
    answered.refusal = PLANNER_FAIL_NOT_RECORDED;
    CHECK_EQ_STR(test, vm_says(&answered), "Not dissolved: the change could not be recorded.\n");
    answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_NOT_RECORDED;
    CHECK_EQ_STR(test, vm_says(&answered), "Not voided: the change could not be recorded.\n");
}

CTEST_SUITE("view_match_words",
            {"every_planner_refusal_prints_its_old_text", t_every_planner_refusal_prints_its_old_text},
            {"every_recon_rejection_prints_its_old_text", t_every_recon_rejection_prints_its_old_text},
            {"an_incomplete_match_says_what_it_holds", t_an_incomplete_match_says_what_it_holds},
            {"a_failed_each_match_says_how_far_it_got", t_a_failed_each_match_says_how_far_it_got},
            {"a_failed_unmatch_or_void_says_it_was_not_recorded", t_a_failed_unmatch_or_void_says_it_was_not_recorded})
