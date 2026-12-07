#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

enum { OCTOBER_CLOSE_S = 1793966400, NOVEMBER_CLOSE_S = 1796112000 };

static uint32_t bill(const char *eik, const char *issued, const char *supplier) {
    vp_invoice_seed seed = {.kind = INVOICES_KIND_INVOICE, .currency = VP_EUR, .net_cents = 1000, .gross_cents = 1200,
                            .issued_day = issued, .eik = eik, .supplier = supplier};
    return vp_invoice(&seed);
}

static void t_a_class_set_for_an_unknown_supplier_says_so(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_STOCK);
    CHECK(test, vp_open());
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "204000028"),
                 "Set 204000028 (no invoice yet) to stock.\n"
                 "Invoices of this supplier: 0; closed months affected: none.\n");
}

static void t_a_supplier_without_a_name_reads_no_name_read(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_UTILITIES);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill("204000028", "2026-11-10", NULL), 1);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "204000028"),
                 "Set 204000028 (no name read) to utilities.\n"
                 "Invoices of this supplier: 1; closed months affected: none.\n");
}

static void t_the_latest_invoice_names_the_supplier(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_RENT);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill("204000028", "2026-11-10", "Old Name Ltd"), 1);
    CHECK_EQ_U64(test, bill("204000028", "2026-11-12", "New Name Ltd"), 2);
    CHECK_EQ_U64(test, bill("204000028", "2026-11-11", "Middle Name Ltd"), 3);
    CHECK_EQ_U64(test, bill("204000035", "2026-11-30", "Other Ltd"), 4);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "204000028"),
                 "Set 204000028 (New Name Ltd) to rent.\n"
                 "Invoices of this supplier: 3; closed months affected: none.\n");
}

static void t_an_equal_issued_day_takes_the_later_invoice(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_MARKETING);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill("204000028", "2026-11-10", "First Ltd"), 1);
    CHECK_EQ_U64(test, bill("204000028", "2026-11-10", "Second Ltd"), 2);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "204000028"),
                 "Set 204000028 (Second Ltd) to marketing.\n"
                 "Invoices of this supplier: 2; closed months affected: none.\n");
}

static void t_closed_months_of_the_supplier_are_listed_once(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_SERVICES);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill("204000028", "2026-10-10", "Example Supplier Ltd"), 1);
    CHECK_EQ_U64(test, bill("204000028", "2026-11-02", "Example Supplier Ltd"), 2);
    CHECK_EQ_U64(test, bill("204000028", "2026-11-09", "Example Supplier Ltd"), 3);
    CHECK_EQ_U64(test, bill("204000035", "2026-09-09", "Other Ltd"), 4);
    CHECK(test, vp_close("2026-10-01", OCTOBER_CLOSE_S, false));
    CHECK(test, vp_close("2026-11-01", NOVEMBER_CLOSE_S, false));
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "204000028"),
                 "Set 204000028 (Example Supplier Ltd) to services.\n"
                 "Invoices of this supplier: 3; closed months affected: 2026-10, 2026-11.\n");
}

static void t_an_open_month_is_not_affected(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_EQUIPMENT);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill("204000028", "2026-10-10", "Example Supplier Ltd"), 1);
    CHECK_EQ_U64(test, bill("204000028", "2026-11-09", "Example Supplier Ltd"), 2);
    CHECK(test, vp_close("2026-10-01", OCTOBER_CLOSE_S, false));
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "204000028"),
                 "Set 204000028 (Example Supplier Ltd) to equipment.\n"
                 "Invoices of this supplier: 2; closed months affected: 2026-10.\n");
}

static void t_a_removed_class_is_worded_as_removed(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_NONE);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill("2040000280001", "2026-11-09", "Example Supplier Ltd"), 1);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "2040000280001"),
                 "Removed the class of 2040000280001 (Example Supplier Ltd).\n"
                 "Invoices of this supplier: 1; closed months affected: none.\n");
}

static void t_an_unchanged_class_is_not_an_error(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_UNCHANGED, BOOKS_CLASS_FEES);
    bool is_error = true;
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill("204000074", "2026-11-09", "Card Fees Ltd"), 1);
    CHECK_EQ_STR(test, vp_text(&answered, "204000074", &is_error), "Unchanged: 204000074 (Card Fees Ltd) is already fees.\n");
    CHECK(test, !is_error);
    answered = vp_class_answer(BOOKS_OUTCOME_UNCHANGED, BOOKS_CLASS_NONE);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, "204000099"), "Unchanged: 204000099 (no invoice yet) is already without a class.\n");
}

static void t_a_refused_class_gives_the_old_words(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_REFUSED, BOOKS_CLASS_STOCK);
    CHECK(test, vp_open());
    answered.reason = BOOKS_MONTHEND_REJECT_BAD_FIELD;
    CHECK(test, vp_error_is(&answered, "204000028", "Refused: the class is not valid (a field outside its limits); nothing changed.\n"));
    answered.reason = BOOKS_MONTHEND_REJECT_FULL;
    CHECK(test, vp_error_is(&answered, "204000028",
                            "Refused: the month-end store is full (240 months, 2048 marks or 512 classes); nothing changed.\n"));
    answered.reason = BOOKS_MONTHEND_REJECT_CLOSED;
    CHECK(test, vp_error_is(&answered, "204000028", "Refused: the change is not valid (reason 4); nothing changed.\n"));
}

static void t_a_tail_that_is_not_an_eik_is_not_available(ctest_t *test) {
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_STOCK);
    CHECK(test, vp_open());
    CHECK(test, vp_broken_reply(&answered, "", false));
    CHECK(test, vp_broken_reply(&answered, "20400002", false));
    CHECK(test, vp_broken_reply(&answered, "20400002X", false));
    CHECK(test, vp_broken_reply(&answered, "20400002800011", false));
    CHECK(test, vp_broken_reply(&answered, "204000028001", false));
    answered = vp_class_answer(BOOKS_OUTCOME_REFUSED, BOOKS_CLASS_STOCK);
    CHECK(test, vp_broken_reply(&answered, "abc", false));
}

static void t_a_class_past_nine_is_not_available(ctest_t *test) {
    vp_direct given = {.tail = (const unsigned char *)"204000028", .tail_bytes = 9};
    books_answered answered = vp_class_answer(BOOKS_OUTCOME_DONE, BOOKS_CLASS_MAX + 1);
    static vp_capture capture;
    core_str_t text;
    bool is_error = false;
    CHECK(test, vp_open());
    answered.text_bytes = 9;
    vp_direct_run(&answered, &given, &capture);
    CHECK_EQ_U64(test, capture.commits, 1);
    CHECK(test, vp_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, is_error && text.len == strlen(vp_not_available) && memcmp(text.ptr, vp_not_available, text.len) == 0);
}

CTEST_SUITE("view_pnl_class", {"a_class_set_for_an_unknown_supplier_says_so", t_a_class_set_for_an_unknown_supplier_says_so},
            {"a_supplier_without_a_name_reads_no_name_read", t_a_supplier_without_a_name_reads_no_name_read},
            {"the_latest_invoice_names_the_supplier", t_the_latest_invoice_names_the_supplier},
            {"an_equal_issued_day_takes_the_later_invoice", t_an_equal_issued_day_takes_the_later_invoice},
            {"closed_months_of_the_supplier_are_listed_once", t_closed_months_of_the_supplier_are_listed_once},
            {"an_open_month_is_not_affected", t_an_open_month_is_not_affected},
            {"a_removed_class_is_worded_as_removed", t_a_removed_class_is_worded_as_removed},
            {"an_unchanged_class_is_not_an_error", t_an_unchanged_class_is_not_an_error},
            {"a_refused_class_gives_the_old_words", t_a_refused_class_gives_the_old_words},
            {"a_tail_that_is_not_an_eik_is_not_available", t_a_tail_that_is_not_an_eik_is_not_available},
            {"a_class_past_nine_is_not_available", t_a_class_past_nine_is_not_available})
