#include "tools/parity/cases/notifications/ntcase_story.h"

#include "systems/club/notify/alerts/alerts.h"

enum {
    TIME_SUMMER = 1783069200,
    TIME_WINTER = 1798279200,
    AMOUNT_CARD_GAP = 2350,
    AMOUNT_INVOICE = 41280,
    AMOUNT_SMALL = 5,
    AMOUNT_NEGATIVE = -400,
    AMOUNT_LARGE_NEGATIVE = -123456789,
    PERSON_UNKNOWN = 500,
    PERSON_OTHER_UNKNOWN = 501
};

static const char long_note[] =
    "Called the supplier twice, caf\xc3\xa9 closed; waiting for the corrected invoice and the new delivery date, "
    "then payment goes out on the first working day.";

const ntcase_story_opened ntcase_story_opened_rows[] = {
    {NOTIFY_KIND_PAYMENT_OVERDUE, {{0, 4, 4, NULL}}, NULL, 0, {"2026-11-28", 12, 0, 0}, "Payment request 4 overdue"},
    {NOTIFY_KIND_CARD_GAP, {{0, 4, 0, "2026-11-27"}}, "2026-11-27", AMOUNT_CARD_GAP, {"2026-11-28", 12, 0, 0}, "Card income above receipts"},
    {NOTIFY_KIND_ADAPTER_FAILING, {{0, 4, 4, NULL}, {4, 4, 0, "2026-11-19"}}, NULL, 0, {"2026-11-20", 6, 0, 0}, "Card payments not synced 24 h"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 4000000000u, NULL}}, NULL, AMOUNT_INVOICE, {"2026-11-15", 9, 15, 0}, "Invoice 0000123 not paid"},
    {NOTIFY_KIND_STATEMENT_MISSING, {{0, 1, 3, NULL}, {1, 4, 0, "2026-11-01"}}, NULL, 0, {"2026-11-02", 8, 0, 0}, "Statement 3 2026-11"},
    {NOTIFY_KIND_FISCAL_MISSING, {{0, 1, 2, NULL}, {1, 4, 0, "2026-11-01"}}, NULL, 0, {"2026-11-02", 8, 0, 0}, "Fiscal 2 2026-11"},
    {NOTIFY_KIND_UNMATCHED, {{0, 4, 0, "2026-10-01"}}, NULL, 0, {"2026-11-02", 8, 0, 0}, "Unmatched money 2026-10"},
    {NOTIFY_KIND_MONTH_OPEN, {{0, 4, 0, "2026-10-01"}}, NULL, 0, {"2026-11-02", 8, 0, 0}, "Month 2026-10 not closed"},
    {NOTIFY_KIND_CLOSED_CHANGED, {{0, 4, 0, "2026-09-01"}, {4, 1, 2, NULL}}, NULL, 0, {"2026-11-03", 8, 0, 0}, "Closed month 2026-09 changed"},
    {NOTIFY_KIND_LABOUR_FINDING, {{0, 4, 7, NULL}, {4, 4, 0, "2026-11-23"}, {8, 1, 3, NULL}}, "2026-11-25", 0, {"2026-11-26", 7, 30, 0},
     "Labour rule 3 2026-11-25"},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, {{0, 4, 0, "2026-12-01"}}, NULL, 0, {"2026-11-26", 7, 30, 0}, "Schedule 2026-12 not approved"},
    {NOTIFY_KIND_COVERAGE, {{0, 4, 0, "2026-11-28"}}, "2026-11-28", 0, {"2026-11-29", 7, 30, 0}, "Staffing 2026-11-28"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 31, NULL}, {8, 1, 1, NULL}, {15, 1, 0xAB, NULL}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Wide"},
    {NOTIFY_KIND_PAYMENT_OVERDUE, {{4, 4, 5, NULL}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Zero"},
    {NOTIFY_KIND_STATEMENT_MISSING, {{0, 1, 0, NULL}, {1, 4, 0, "2026-11-01"}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Account zero"},
    {NOTIFY_KIND_FISCAL_MISSING, {{0, 1, 0, NULL}, {1, 4, 0, "2026-11-01"}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Device zero"},
    {NOTIFY_KIND_UNMATCHED, {{0, 4, 0, "2026-10-15"}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Not a month start"},
    {NOTIFY_KIND_CLOSED_CHANGED, {{0, 4, 0, "2026-09-01"}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Closed without a close"},
    {NOTIFY_KIND_LABOUR_FINDING, {{0, 4, 7, NULL}, {4, 4, 0, "2026-11-25"}, {8, 1, 3, NULL}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Week not a Monday"},
    {NOTIFY_KIND_LABOUR_FINDING, {{0, 4, 7, NULL}, {4, 4, 0, "2026-11-23"}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Finding without a rule"},
    {NOTIFY_KIND_COVERAGE, {{0, 4, 1, NULL}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Night outside the century"},
    {NOTIFY_KIND_UNMATCHED, {{0, 4, 0, "2026-10-01"}, {12, 1, 1, NULL}}, NULL, 0, {"2026-11-05", 12, 0, 0}, "Bytes past the layout"},
    {NOTIFY_KIND_CARD_GAP, {{0, 4, 9, NULL}}, "2026-11-27", AMOUNT_NEGATIVE, {"2026-11-06", 12, 0, 0}, "Gap"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 9, NULL}}, NULL, AMOUNT_SMALL, {"2026-11-06", 12, 0, 0}, "Small"},
    {NOTIFY_KIND_PAYMENT_OVERDUE, {{0, 4, 9, NULL}}, NULL, AMOUNT_LARGE_NEGATIVE, {"2026-11-06", 12, 0, 0}, "Large"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 1, NULL}}, NULL, 0, {NULL, 0, 0, TIME_SUMMER}, "Summer"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 2, NULL}}, NULL, 0, {NULL, 0, 0, TIME_WINTER}, "Winter"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 41, NULL}}, NULL, 0, {"2026-11-30", 23, 59, 0}, "Edge before midnight"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 42, NULL}}, NULL, 0, {"2026-12-01", 0, 0, 0}, "Edge at midnight"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 43, NULL}}, NULL, 0, {"2026-07-31", 23, 59, 0}, "Summer edge before midnight"},
    {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 44, NULL}}, NULL, 0, {"2026-08-01", 0, 0, 0}, "Summer edge at midnight"},
};

const size_t ntcase_story_opened_count = sizeof ntcase_story_opened_rows / sizeof ntcase_story_opened_rows[0];

const ntcase_story_done ntcase_story_done_rows[] = {
    {3, 1, {"2026-11-29", 9, 5, 0}, NULL, 0},
    {4, 2, {"2026-11-20", 10, 42, 0}, "key renewed in the portal", 0},
    {5, PERSON_UNKNOWN, {"2026-11-16", 8, 0, 0}, long_note, 0},
    {6, PERSON_OTHER_UNKNOWN, {"2026-11-29", 9, 7, 0}, NULL, 0},
    {7, 3, {"2026-11-04", 9, 0, 0}, NULL, 0},
    {28, 1, {"2026-12-27", 9, 5, 0}, "\xd0\xbf\xd0\xbb\xd0\xb0\xd1\x82\xd0\xb5\xd0\xbd\xd0\xbe \xd0\xb2 \xd0\xb1\xd1\x80\xd0\xbe\xd0\xb9", 0},
};

const size_t ntcase_story_done_count = sizeof ntcase_story_done_rows / sizeof ntcase_story_done_rows[0];
