#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

static const char *const month[] = {
    "{\"date\":\"2026-11-01\",\"direction\":\"in\",\"kind\":\"opening\",\"amount\":500,\"counterparty\":\"Owner\","
    "\"note\":\"opening float\"}",
    "{\"date\":\"2026-11-02\",\"direction\":\"in\",\"till\":\"door\",\"amount\":120,\"counterparty\":\"Door till\","
    "\"note\":\"door cash\"}",
    "{\"date\":\"2026-11-02\",\"direction\":\"in\",\"till\":\"bar\",\"amount\":340.5,\"counterparty\":\"Bar till\","
    "\"note\":\"bar cash\"}",
    "{\"date\":\"2026-11-03\",\"direction\":\"out\",\"amount\":60,\"counterparty\":\"Cleaner\",\"note\":\"weekly "
    "cleaning\"}",
    "{\"date\":\"2026-11-04\",\"direction\":\"out\",\"category\":\"supplies\",\"amount\":18.4,\"counterparty\":"
    "\"Lemon Stall\",\"note\":\"lemons\"}",
    "{\"date\":\"2026-11-05\",\"direction\":\"out\",\"category\":\"materials\",\"amount\":32.1,\"counterparty\":"
    "\"Hardware Shop\",\"note\":\"tape and cable ties\"}",
    "{\"date\":\"2026-11-06\",\"direction\":\"out\",\"category\":\"delivery_handling\",\"amount\":12,"
    "\"counterparty\":\"Courier\",\"note\":\"boxes\"}",
    "{\"date\":\"2026-11-07\",\"direction\":\"out\",\"category\":\"supplier_delivery\",\"amount\":210,"
    "\"counterparty\":\"Drinks Wholesale\",\"note\":\"crates of soda\"}",
    "{\"date\":\"2026-11-08\",\"direction\":\"out\",\"category\":\"transport_waste\",\"amount\":25,\"counterparty\":"
    "\"Waste Van\",\"note\":\"bottles\"}",
    "{\"date\":\"2026-11-09\",\"direction\":\"out\",\"kind\":\"refund\",\"amount\":15,\"counterparty\":\"Guest\","
    "\"note\":\"ticket refunded at the door\"}",
    "{\"date\":\"2026-11-10\",\"direction\":\"in\",\"kind\":\"transfer\",\"category\":\"owner_transfer\",\"amount\":"
    "300,\"counterparty\":\"Owner\",\"note\":\"float top-up\"}",
    "{\"date\":\"2026-11-11\",\"direction\":\"out\",\"kind\":\"transfer\",\"category\":\"owner_transfer\",\"amount\":"
    "400,\"counterparty\":\"Owner\",\"note\":\"cash to the owner\"}",
    "{\"date\":\"2026-11-12\",\"direction\":\"out\",\"kind\":\"transfer\",\"category\":\"staff_advance\",\"amount\":"
    "50,\"counterparty\":\"Вера Иванова\",\"note\":\"аванс\"}",
    "{\"date\":\"2026-11-13\",\"direction\":\"in\",\"kind\":\"transfer\",\"category\":\"staff_advance\",\"amount\":"
    "50,\"counterparty\":\"Вера Иванова\",\"note\":\"върнат аванс\"}",
    "{\"date\":\"2026-11-14\",\"direction\":\"in\",\"kind\":\"transfer\",\"category\":\"pass_through\",\"amount\":80,"
    "\"counterparty\":\"Bank\",\"note\":\"change from the bank\"}",
    "{\"date\":\"2026-11-15\",\"direction\":\"out\",\"kind\":\"transfer\",\"category\":\"pass_through\",\"amount\":"
    "80,\"counterparty\":\"Bank\",\"note\":\"deposit\"}",
    "{\"date\":\"2026-11-16\",\"direction\":\"in\",\"kind\":\"correction\",\"amount\":2.5,\"counterparty\":\"Till\","
    "\"note\":\"coins found behind the till\"}",
    "{\"date\":\"2026-11-17\",\"direction\":\"out\",\"kind\":\"correction\",\"amount\":1.2,\"counterparty\":\"Till\","
    "\"note\":\"short\"}",
    "{\"date\":\"2026-11-18\",\"direction\":\"in\",\"amount\":45,\"counterparty\":\"Coat check\",\"note\":\"coat "
    "check\"}",
};

static const ltfx_receipt_t fifteen_cash = {SALES_REG_DOOR, SALES_KIND_SALE, 1500, 0};

static bool all_ok(const char *tool, const char *const *calls, size_t n) {
    size_t at;
    for (at = 0; at < n; at++) {
        bool is_error = true;
        ltfx_call(tool, calls[at], &is_error);
        if (is_error) return false;
    }
    return true;
}

static bool build_rest(void) {
    const char *const late[] = {"{\"date\":\"2026-11-22\",\"direction\":\"in\",\"till\":\"bar\",\"amount\":200,"
                                "\"counterparty\":\"Bar till\",\"note\":\"bar cash\"}",
                                "{\"date\":\"2026-11-26\",\"direction\":\"out\",\"amount\":99,\"counterparty\":\"Wrong "
                                "Shop\",\"note\":\"booked by mistake\"}"};
    const char *const after[] = {"{\"date\":\"2026-11-29\",\"direction\":\"out\",\"amount\":10,\"counterparty\":"
                                 "\"Ice Works\",\"note\":\"ice\"}"};
    const char *const counts[] = {"{\"date\":\"2026-11-20\",\"total\":534.3}",
                                  "{\"date\":\"2026-11-22\",\"total\":730}"};
    const char *const loose[] = {"{\"date\":\"2026-11-28\",\"total\":870,\"book_difference\":false}"};
    const char *const till[] = {"{\"date\":\"2026-11-25\"}"};
    const char *const voids[] = {"{\"entry_id\":23,\"reason\":\"wrong shop\"}"};
    return all_ok("record_cash_count", counts, 1) && all_ok("add_cash_entry", late, 1) &&
           all_ok("record_cash_count", counts + 1, 1) && ltfx_receipts(500, 10, "2026-11-25", &fifteen_cash) &&
           ltfx_taken(ltfx_local("2026-11-26", 12, 0)) && all_ok("book_till_cash", till, 1) &&
           all_ok("add_cash_entry", late + 1, 1) && all_ok("void_cash_entry", voids, 1) &&
           all_ok("record_cash_count", loose, 1) && all_ok("add_cash_entry", after, 1);
}

static bool build_month(void) {
    if (!ltfx_open(ltfx_local("2026-11-30", 23, 0))) return false;
    return all_ok("add_cash_entry", month, sizeof month / sizeof month[0]) && build_rest();
}

static int64_t cents_at(const char *text) {
    int64_t sign = 1, euros = 0;
    if (*text == '-' || *text == '+') sign = *text++ == '-' ? -1 : 1;
    while (*text >= '0' && *text <= '9') euros = euros * 10 + (*text++ - '0');
    if (*text != '.') return INT64_MIN;
    return sign * (euros * 100 + (text[1] - '0') * 10 + (text[2] - '0'));
}

static int64_t cents_after(const char *line, const char *label) {
    const char *found = strstr(line, label);
    return found == NULL ? INT64_MIN : cents_at(found + strlen(label));
}

static bool entry_moves(const char *line, int64_t *balance) {
    const char *head = strstr(line, ": ");
    if (head == NULL || strstr(head, ": VOIDED, was ") == head) return true;
    if (strncmp(head, ": in ", 5) == 0) *balance += cents_at(head + 5);
    else if (strncmp(head, ": out ", 6) == 0) *balance -= cents_at(head + 6);
    else return false;
    return true;
}

static size_t running_balance_breaks(const char *text, int64_t *closing) {
    static char line[4096];
    int64_t balance = cents_after(ltfx_line(text, 0), "Book balance before 2026-11-01: ");
    size_t at, breaks = 0;
    for (at = 1; *strcpy(line, ltfx_line(text, at)) != 0; at++) {
        if (strncmp(line, "Book balance after ", 19) == 0) {
            *closing = cents_after(line, ": ");
            return breaks + (*closing != balance);
        }
        if (strlen(line) < 17 || strncmp(line + 10, " entry ", 7) != 0) continue;
        if (!entry_moves(line, &balance) || cents_after(line, "| balance ") != balance) breaks++;
    }
    return breaks + 1u;
}

static void t_every_line_of_the_month_carries_the_running_balance(ctest_t *t) {
    const char *text;
    int64_t closing = 0;
    CHECK(t, build_month());
    text = ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}");
    CHECK_EQ_STR(t, ltfx_line(text, 0), "27 lines in the cash ledger from 2026-11-01 to 2026-11-30. Amounts in EUR. "
                                        "Book balance before 2026-11-01: 0.00.");
    CHECK_EQ_U64(t, running_balance_breaks(text, &closing), 0);
    CHECK_EQ_I64(t, closing, 87000);
    CHECK_EQ_I64(t, ledger_balance(ltfx_ctx()->ledger), 87000);
}

static void t_the_month_lists_each_kind_with_its_own_words(ctest_t *t) {
    const char *text;
    CHECK(t, build_month());
    text = ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}");
    CHECK_EQ_STR(t, ltfx_line(text, 1), "2026-11-01 entry 1: in 500.00 | opening/operations | Owner | balance "
                                        "500.00 | by Ana Petrova 2026-11-30 23:00 | note: opening float");
    CHECK(t, strstr(text, "2026-11-02 entry 2: in 120.00 | income/operations | till door | Door till | balance 620.00")
                 != NULL);
    CHECK(t, strstr(text, "2026-11-12 entry 13: out 50.00 | transfer/staff_advance | Вера Иванова | balance 438.00 | "
                          "by Ana Petrova 2026-11-30 23:00 | note: аванс\n") != NULL);
    CHECK(t, strstr(text, "2026-11-20 count 1: counted 534.30 | book 534.30 | difference +0.00 (exact) | by Ana "
                          "Petrova 2026-11-30 23:00\n") != NULL);
    CHECK(t, strstr(text, "2026-11-22 entry 21: out 4.30 | correction/count_reconciliation | (none) | balance 730.00 | "
                          "by Ana Petrova 2026-11-30 23:00 | correction of count 2\n") != NULL);
    CHECK(t, strstr(text, "2026-11-26 entry 23: VOIDED, was out 99.00 | expense/operations | Wrong Shop | balance "
                          "880.00 | by Ana Petrova 2026-11-30 23:00 | voided by Ana Petrova 2026-11-30 23:00: wrong "
                          "shop | note: booked by mistake\n") != NULL);
    CHECK(t, strstr(text, "2026-11-28 count 3: counted 870.00 | book 880.00 | difference -10.00 (within 10.00: till "
                          "change) | by Ana Petrova 2026-11-30 23:00\n") != NULL);
}

static void t_a_kind_filter_lists_only_those_entries_and_no_counts(ctest_t *t) {
    const char *text;
    size_t at, lines = 0;
    CHECK(t, build_month());
    text = ltfx_ok("list_cash_ledger",
                   "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"kind\":\"expense\"}");
    CHECK_EQ_STR(t, ltfx_line(text, 0), "8 lines in the cash ledger from 2026-11-01 to 2026-11-30, entries only (kind "
                                        "expense). Amounts in EUR. Book balance before 2026-11-01: 0.00.");
    for (at = 1; at <= 8; at++) lines += strstr(ltfx_line(text, at), "expense/") != NULL;
    CHECK_EQ_U64(t, lines, 8);
    CHECK(t, strstr(text, " count ") == NULL);
    CHECK_EQ_STR(t, ltfx_line(text, 9), "Book balance after 2026-11-30: 870.00.");
}

static void t_filters_combine_and_are_named_in_the_first_line(ctest_t *t) {
    const char *text;
    CHECK(t, build_month());
    text = ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"direction\":"
                                       "\"out\",\"category\":\"supplies\"}");
    CHECK_EQ_STR(t, ltfx_line(text, 0), "1 line in the cash ledger from 2026-11-01 to 2026-11-30, entries only "
                                        "(category supplies, direction out). Amounts in EUR. Book balance before "
                                        "2026-11-01: 0.00.");
    text = ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"kind\":"
                                       "\"transfer\",\"category\":\"staff_advance\",\"direction\":\"in\"}");
    CHECK_EQ_STR(t, ltfx_line(text, 1), "2026-11-13 entry 14: in 50.00 | transfer/staff_advance | Вера Иванова | "
                                        "balance 488.00 | by Ana Petrova 2026-11-30 23:00 | note: върнат "
                                        "аванс");
    CHECK_EQ_STR(t, ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"kind\":"
                                                "\"opening\",\"direction\":\"out\"}"),
                 "No lines in the cash ledger from 2026-11-01 to 2026-11-30, entries only (kind opening, direction "
                 "out). Book balance after 2026-11-30: 870.00 EUR.\n");
}

static void t_an_empty_range_says_no_lines_with_the_balance(ctest_t *t) {
    CHECK(t, build_month());
    CHECK_EQ_STR(t, ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-10-01\",\"to_date\":\"2026-10-31\"}"),
                 "No lines in the cash ledger from 2026-10-01 to 2026-10-31. Book balance after 2026-10-31: 0.00 "
                 "EUR.\n");
    CHECK_EQ_STR(t, ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-11-30\",\"to_date\":\"2026-11-30\"}"),
                 "No lines in the cash ledger from 2026-11-30 to 2026-11-30. Book balance after 2026-11-30: 870.00 "
                 "EUR.\n");
}

static void t_the_default_range_is_the_last_seven_nights(ctest_t *t) {
    CHECK(t, build_month());
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("list_cash_ledger", NULL), 0),
                 "4 lines in the cash ledger from 2026-11-24 to 2026-11-30. Amounts in EUR. Book balance before "
                 "2026-11-24: 730.00.");
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("list_cash_ledger", "{\"to_date\":\"2026-11-02\"}"), 0),
                 "3 lines in the cash ledger from 2026-10-27 to 2026-11-02. Amounts in EUR. Book balance before "
                 "2026-10-27: 0.00.");
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("list_cash_counts", NULL), 0),
                 "3 counts from 2025-11-30 to 2026-11-30. Amounts in EUR.");
}

static void t_the_summary_sums_by_kind_and_category(ctest_t *t) {
    CHECK(t, build_month());
    CHECK_EQ_STR(t, ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-11-09\",\"to_date\":\"2026-11-17\"}"),
                 "Cash ledger from 2026-11-09 to 2026-11-17 (9 nights). Amounts in EUR.\n"
                 "Book balance before 2026-11-09: 603.00; after 2026-11-17: 489.30; change -113.70.\n"
                 "In 432.50 in 4 entries; out 546.20 in 5 entries.\n"
                 "in transfer/staff_advance 50.00 (1 entry)\n"
                 "in transfer/owner_transfer 300.00 (1 entry)\n"
                 "in transfer/pass_through 80.00 (1 entry)\n"
                 "in correction/count_reconciliation 2.50 (1 entry)\n"
                 "out refund/operations 15.00 (1 entry)\n"
                 "out transfer/staff_advance 50.00 (1 entry)\n"
                 "out transfer/owner_transfer 400.00 (1 entry)\n"
                 "out transfer/pass_through 80.00 (1 entry)\n"
                 "out correction/count_reconciliation 1.20 (1 entry)\n"
                 "Counts: none.\n");
}

static int64_t cells_sum(const char *text, const char *start) {
    int64_t sum = 0;
    size_t at;
    for (at = 0; *ltfx_line(text, at) != 0; at++) {
        const char *line = ltfx_line(text, at);
        const char *open = strrchr(line, '(');
        if (strncmp(line, start, strlen(start)) != 0 || open == NULL || open == line) continue;
        while (open > line && open[-1] == ' ') open--;
        while (open > line && open[-1] != ' ') open--;
        sum += cents_at(open);
    }
    return sum;
}

static void t_the_month_summary_cells_add_up_to_the_flows(ctest_t *t) {
    const char *text;
    int64_t in_cents, out_cents;
    CHECK(t, build_month());
    text = ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}");
    in_cents = cents_after(ltfx_line(text, 2), "In ");
    out_cents = cents_after(ltfx_line(text, 2), "; out ");
    CHECK_EQ_STR(t, ltfx_line(text, 2), "In 1788.00 in 10 entries; out 918.00 in 13 entries; 1 voided entry not "
                                        "counted.");
    CHECK_EQ_I64(t, cells_sum(text, "in "), in_cents);
    CHECK_EQ_I64(t, cells_sum(text, "out "), out_cents);
    CHECK_EQ_I64(t, in_cents - out_cents, 87000);
    CHECK(t, strstr(text, "voided entry not counted.\nin income/operations 855.50 (5 entries)\n") != NULL);
    CHECK(t, strstr(text, "\nin opening/operations 500.00 (1 entry)\nout expense/operations 70.00 (2 entries)\n") !=
                 NULL);
    CHECK(t, strstr(text, "\nTill cash booked: 810.50 in 4 entries.\n") != NULL);
    CHECK(t, strstr(text, "\nCounts: 3: exact 1, till change 2, recheck 0, real gap 0; differences sum -14.30; 1 "
                          "booked as a correction.\n") != NULL);
}

static void t_the_month_summary_lists_the_nights_with_till_cash(ctest_t *t) {
    const char *text;
    CHECK(t, build_month());
    text = ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}");
    CHECK(t, strstr(text, "included):\n"
                          "2026-11-02 Mon | POS cash 0.00 | booked 460.50 | difference +460.50\n"
                          "2026-11-22 Sun | POS cash 0.00 | booked 200.00 | difference +200.00\n"
                          "2026-11-25 Wed | POS cash 150.00 | booked 150.00 | difference +0.00\n"
                          "POS cash 150.00 on 3 nights; till cash booked on those nights 810.50; difference +660.50; 0 "
                          "nights not booked.\n") != NULL);
}

static void t_the_counts_of_the_month_show_cash_since_the_count_before(ctest_t *t) {
    CHECK(t, build_month());
    CHECK_EQ_STR(t, ltfx_ok("list_cash_counts", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}"),
                 "3 counts from 2026-11-01 to 2026-11-30. Amounts in EUR.\n"
                 "2026-11-20 count 1: counted 534.30 | book 534.30 | difference +0.00 (exact) | by Ana Petrova "
                 "2026-11-30 23:00 | since the start: in 1438.00, out 903.70 in 19 entries\n"
                 "2026-11-22 count 2: counted 730.00 | book 734.30 | difference -4.30 (within 10.00: till change) | "
                 "by Ana Petrova 2026-11-30 23:00 | difference booked as entry 21 | since count 1: in 200.00, out "
                 "0.00 in 1 entry\n"
                 "2026-11-28 count 3: counted 870.00 | book 880.00 | difference -10.00 (within 10.00: till change) | "
                 "by Ana Petrova 2026-11-30 23:00 | since count 2: in 150.00, out 0.00 in 1 entry (1 voided)\n");
}

CTEST_SUITE("ledgertool_month",
            {"every_line_of_the_month_carries_the_running_balance",
             t_every_line_of_the_month_carries_the_running_balance},
            {"the_month_lists_each_kind_with_its_own_words", t_the_month_lists_each_kind_with_its_own_words},
            {"a_kind_filter_lists_only_those_entries_and_no_counts",
             t_a_kind_filter_lists_only_those_entries_and_no_counts},
            {"filters_combine_and_are_named_in_the_first_line", t_filters_combine_and_are_named_in_the_first_line},
            {"an_empty_range_says_no_lines_with_the_balance", t_an_empty_range_says_no_lines_with_the_balance},
            {"the_default_range_is_the_last_seven_nights", t_the_default_range_is_the_last_seven_nights},
            {"the_summary_sums_by_kind_and_category", t_the_summary_sums_by_kind_and_category},
            {"the_month_summary_cells_add_up_to_the_flows", t_the_month_summary_cells_add_up_to_the_flows},
            {"the_month_summary_lists_the_nights_with_till_cash", t_the_month_summary_lists_the_nights_with_till_cash},
            {"the_counts_of_the_month_show_cash_since_the_count_before",
             t_the_counts_of_the_month_show_cash_since_the_count_before})
