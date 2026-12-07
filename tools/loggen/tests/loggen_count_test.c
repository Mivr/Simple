#include "ctest/ctest.h"
#include "tools/loggen/tests/fillkit.h"

typedef struct count_pin {
    uint32_t shard;
    const char *form;
    uint32_t calls;
} count_pin;

static void check_pins(ctest_t *test, const count_pin *pins, size_t total) {
    for (size_t index = 0; index < total; index++) {
        CHECK_EQ_U64(test, fillkit_count_calls(pins[index].shard, pins[index].form), pins[index].calls);
    }
}

static const count_pin people_cap_pins[] = {
    {0, "people.add", 1},
};

static void t_fill_chain_reaches_people_cap_by_count(ctest_t *test) {
    check_pins(test, people_cap_pins, sizeof people_cap_pins / sizeof people_cap_pins[0]);
}

static const count_pin resv_cap_pins[] = {
    {0, "reservations.book", 49},
    {0, "reservations.update", 209},
};

static void t_fill_chain_reaches_resv_cap_by_count(ctest_t *test) {
    check_pins(test, resv_cap_pins, sizeof resv_cap_pins / sizeof resv_cap_pins[0]);
}

static const count_pin resv_changes_cap_pins[] = {
    {0, "reservations.update", 209},
};

static void t_fill_chain_reaches_resv_changes_cap_by_count(ctest_t *test) {
    check_pins(test, resv_changes_cap_pins, sizeof resv_changes_cap_pins / sizeof resv_changes_cap_pins[0]);
}

static const count_pin requests_cap_pins[] = {
    {1, "feedback.request", 513},
    {1, "feedback.report", 512},
};

static void t_fill_chain_reaches_requests_cap_by_count(ctest_t *test) {
    check_pins(test, requests_cap_pins, sizeof requests_cap_pins / sizeof requests_cap_pins[0]);
}

static const count_pin requests_comments_cap_pins[] = {
    {1, "feedback.comment", 4097},
};

static void t_fill_chain_reaches_requests_comments_cap_by_count(ctest_t *test) {
    check_pins(test, requests_comments_cap_pins, sizeof requests_comments_cap_pins / sizeof requests_comments_cap_pins[0]);
}

static const count_pin requests_changes_cap_pins[] = {
    {2, "feedback.edit", 4097},
};

static void t_fill_chain_reaches_requests_changes_cap_by_count(ctest_t *test) {
    check_pins(test, requests_changes_cap_pins, sizeof requests_changes_cap_pins / sizeof requests_changes_cap_pins[0]);
}

static const count_pin ledger_entries_cap_pins[] = {
    {3, "cash.add", 6145},
};

static void t_fill_chain_reaches_ledger_entries_cap_by_count(ctest_t *test) {
    check_pins(test, ledger_entries_cap_pins, sizeof ledger_entries_cap_pins / sizeof ledger_entries_cap_pins[0]);
}

static const count_pin ledger_counts_cap_pins[] = {
    {14, "cash.count", 513},
};

static void t_fill_chain_reaches_ledger_counts_cap_by_count(ctest_t *test) {
    check_pins(test, ledger_counts_cap_pins, sizeof ledger_counts_cap_pins / sizeof ledger_counts_cap_pins[0]);
}

static const count_pin ledger_voids_cap_pins[] = {
    {14, "cash.void", 513},
};

static void t_fill_chain_reaches_ledger_voids_cap_by_count(ctest_t *test) {
    check_pins(test, ledger_voids_cap_pins, sizeof ledger_voids_cap_pins / sizeof ledger_voids_cap_pins[0]);
}

static const count_pin payreq_cap_pins[] = {
    {5, "bank.request_payment", 2049},
};

static void t_fill_chain_reaches_payreq_cap_by_count(ctest_t *test) {
    check_pins(test, payreq_cap_pins, sizeof payreq_cap_pins / sizeof payreq_cap_pins[0]);
}

static const count_pin notify_cap_pins[] = {
    {5, "bank.request_payment", 2049},
};

static void t_fill_chain_reaches_notify_cap_by_count(ctest_t *test) {
    check_pins(test, notify_cap_pins, sizeof notify_cap_pins / sizeof notify_cap_pins[0]);
}

static const count_pin invoices_cap_pins[] = {
    {6, "invoices.submit_file", 8193},
};

static void t_fill_chain_reaches_invoices_cap_by_count(ctest_t *test) {
    check_pins(test, invoices_cap_pins, sizeof invoices_cap_pins / sizeof invoices_cap_pins[0]);
}

static const count_pin invoices_ibans_cap_pins[] = {
    {7, "invoices.submit_file", 1025},
    {7, "invoices.submit_reading", 1025},
};

static void t_fill_chain_reaches_invoices_ibans_cap_by_count(ctest_t *test) {
    check_pins(test, invoices_ibans_cap_pins, sizeof invoices_ibans_cap_pins / sizeof invoices_ibans_cap_pins[0]);
}

static const count_pin bankbook_accounts_cap_pins[] = {
    {8, "books.set_account", 17},
};

static void t_fill_chain_reaches_bankbook_accounts_cap_by_count(ctest_t *test) {
    check_pins(test, bankbook_accounts_cap_pins, sizeof bankbook_accounts_cap_pins / sizeof bankbook_accounts_cap_pins[0]);
}

static const count_pin bankbook_statements_cap_pins[] = {
    {8, "books.submit_statement", 1025},
};

static void t_fill_chain_reaches_bankbook_statements_cap_by_count(ctest_t *test) {
    check_pins(test, bankbook_statements_cap_pins, sizeof bankbook_statements_cap_pins / sizeof bankbook_statements_cap_pins[0]);
}

static const count_pin bankbook_lines_cap_pins[] = {
    {8, "books.submit_lines", 1025},
};

static void t_fill_chain_reaches_bankbook_lines_cap_by_count(ctest_t *test) {
    check_pins(test, bankbook_lines_cap_pins, sizeof bankbook_lines_cap_pins / sizeof bankbook_lines_cap_pins[0]);
}

static const count_pin monthend_months_cap_pins[] = {
    {11, "monthend.close", 240},
};

static void t_fill_chain_reaches_monthend_months_cap_by_count(ctest_t *test) {
    check_pins(test, monthend_months_cap_pins, sizeof monthend_months_cap_pins / sizeof monthend_months_cap_pins[0]);
}

static const count_pin monthend_marks_cap_pins[] = {
    {11, "monthend.confirm", 2050},
};

static void t_fill_chain_reaches_monthend_marks_cap_by_count(ctest_t *test) {
    check_pins(test, monthend_marks_cap_pins, sizeof monthend_marks_cap_pins / sizeof monthend_marks_cap_pins[0]);
}

static const count_pin recon_matches_cap_pins[] = {
    {13, "books.match", 1777},
};

static void t_fill_chain_reaches_recon_matches_cap_by_count(ctest_t *test) {
    check_pins(test, recon_matches_cap_pins, sizeof recon_matches_cap_pins / sizeof recon_matches_cap_pins[0]);
}

static const count_pin recon_members_cap_pins[] = {
    {13, "books.match", 1777},
    {13, "books.submit_lines", 1025},
};

static void t_fill_chain_reaches_recon_members_cap_by_count(ctest_t *test) {
    check_pins(test, recon_members_cap_pins, sizeof recon_members_cap_pins / sizeof recon_members_cap_pins[0]);
}

static const count_pin recon_months_cap_pins[] = {
    {13, "books.match", 1777},
    {13, "books.submit_statement", 1025},
};

static void t_fill_chain_reaches_recon_months_cap_by_count(ctest_t *test) {
    check_pins(test, recon_months_cap_pins, sizeof recon_months_cap_pins / sizeof recon_months_cap_pins[0]);
}

CTEST_SUITE("loggen_count",
            {"fill_chain_reaches_people_cap_by_count", t_fill_chain_reaches_people_cap_by_count},
            {"fill_chain_reaches_resv_cap_by_count", t_fill_chain_reaches_resv_cap_by_count},
            {"fill_chain_reaches_resv_changes_cap_by_count", t_fill_chain_reaches_resv_changes_cap_by_count},
            {"fill_chain_reaches_requests_cap_by_count", t_fill_chain_reaches_requests_cap_by_count},
            {"fill_chain_reaches_requests_comments_cap_by_count", t_fill_chain_reaches_requests_comments_cap_by_count},
            {"fill_chain_reaches_requests_changes_cap_by_count", t_fill_chain_reaches_requests_changes_cap_by_count},
            {"fill_chain_reaches_ledger_entries_cap_by_count", t_fill_chain_reaches_ledger_entries_cap_by_count},
            {"fill_chain_reaches_ledger_counts_cap_by_count", t_fill_chain_reaches_ledger_counts_cap_by_count},
            {"fill_chain_reaches_ledger_voids_cap_by_count", t_fill_chain_reaches_ledger_voids_cap_by_count},
            {"fill_chain_reaches_payreq_cap_by_count", t_fill_chain_reaches_payreq_cap_by_count},
            {"fill_chain_reaches_notify_cap_by_count", t_fill_chain_reaches_notify_cap_by_count},
            {"fill_chain_reaches_invoices_cap_by_count", t_fill_chain_reaches_invoices_cap_by_count},
            {"fill_chain_reaches_invoices_ibans_cap_by_count", t_fill_chain_reaches_invoices_ibans_cap_by_count},
            {"fill_chain_reaches_bankbook_accounts_cap_by_count", t_fill_chain_reaches_bankbook_accounts_cap_by_count},
            {"fill_chain_reaches_bankbook_statements_cap_by_count", t_fill_chain_reaches_bankbook_statements_cap_by_count},
            {"fill_chain_reaches_bankbook_lines_cap_by_count", t_fill_chain_reaches_bankbook_lines_cap_by_count},
            {"fill_chain_reaches_monthend_months_cap_by_count", t_fill_chain_reaches_monthend_months_cap_by_count},
            {"fill_chain_reaches_monthend_marks_cap_by_count", t_fill_chain_reaches_monthend_marks_cap_by_count},
            {"fill_chain_reaches_recon_matches_cap_by_count", t_fill_chain_reaches_recon_matches_cap_by_count},
            {"fill_chain_reaches_recon_members_cap_by_count", t_fill_chain_reaches_recon_members_cap_by_count},
            {"fill_chain_reaches_recon_months_cap_by_count", t_fill_chain_reaches_recon_months_cap_by_count})
