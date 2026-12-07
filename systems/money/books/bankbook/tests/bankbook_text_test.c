#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static const char fixture_name[] = "Северна Пекарна ЕООД, клон Морска градина";
static const char fixture_reference[] = "Invoice 4410 and 4411, October bread";
static const char fixture_party_account[] = "XX99TEST0000444455556666";

enum { TEXT_LINE = 4 };

static bool line_with_texts(void) {
    static books_line_put line;
    bench_line(&line, bench_day("2026-10-25"), -8800, 4);
    if (!bankbook_bench_open() || !bench_october()) return false;
    line.seq = 4;
    line.flags = BOOKS_LINE_NAME_CUT;
    bench_texts(&line, fixture_name, fixture_reference, fixture_party_account);
    return bench_put_line(1, &line) == BENCH_ACCEPTED;
}

static bool line_missing_its_name(void) {
    static books_line_put line;
    bench_line(&line, bench_day("2026-10-25"), -8800, 4);
    if (!bankbook_bench_open() || !bench_october()) return false;
    line.seq = 4;
    bench_texts(&line, "Bad \xC3 name", fixture_reference, NULL);
    return bench_put_line(1, &line) == BENCH_ACCEPTED;
}

static bool text_is(uint32_t line, uint8_t field, const char *expected) {
    core_str_t text = bankbook_text(bench_book(), line, field);
    return text.len == strlen(expected) && text.ptr != NULL && memcmp(text.ptr, expected, text.len) == 0;
}

static void t_texts_arrive_whole_with_the_line_and_read_back(ctest_t *test) {
    CHECK(test, line_with_texts());
    CHECK_EQ_U64(test, bench_book()->pool_used,
                 strlen(fixture_name) + strlen(fixture_reference) + strlen(fixture_party_account));
    CHECK(test, text_is(TEXT_LINE, BOOKS_TEXT_NAME, fixture_name));
    CHECK(test, text_is(TEXT_LINE, BOOKS_TEXT_REFERENCE, fixture_reference));
    CHECK(test, text_is(TEXT_LINE, BOOKS_TEXT_PARTY_ACCOUNT, fixture_party_account));
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), TEXT_LINE)->flags, BOOKS_LINE_NAME_CUT);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), TEXT_LINE)->text_missing, 0);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), TEXT_LINE, 4).len, 0);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), TEXT_LINE, 0).len, 0);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 1, BOOKS_TEXT_NAME).len, 0);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), TEXT_LINE + 1, BOOKS_TEXT_NAME).len, 0);
    CHECK_EQ_U64(test, bench_book()->n_refused, 0);
}

static void t_a_text_set_fills_a_missing_text_once(ctest_t *test) {
    uint32_t used;
    CHECK(test, line_missing_its_name());
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), TEXT_LINE)->text_missing, BOOKS_MISSING_NAME);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), TEXT_LINE, BOOKS_TEXT_NAME).len, 0);
    CHECK(test, bench_fold_text(TEXT_LINE, BOOKS_TEXT_NAME, fixture_name));
    CHECK(test, text_is(TEXT_LINE, BOOKS_TEXT_NAME, fixture_name));
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), TEXT_LINE)->text_missing, 0);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), TEXT_LINE)->name_len, strlen(fixture_name));
    used = bench_book()->pool_used;
    CHECK(test, bench_fold_text(TEXT_LINE, BOOKS_TEXT_NAME, "Another name"));
    CHECK(test, text_is(TEXT_LINE, BOOKS_TEXT_NAME, fixture_name));
    CHECK(test, bench_fold_text(TEXT_LINE, BOOKS_TEXT_REFERENCE, "Another reference"));
    CHECK(test, text_is(TEXT_LINE, BOOKS_TEXT_REFERENCE, fixture_reference));
    CHECK_EQ_U64(test, bench_book()->pool_used, used);
    CHECK_EQ_U64(test, bench_book()->n_refused, 0);
}

static void t_a_text_set_the_fold_cannot_place_is_counted_as_refused(ctest_t *test) {
    CHECK(test, line_missing_its_name());
    CHECK(test, bench_fold_text(TEXT_LINE, BOOKS_TEXT_PARTY_ACCOUNT, fixture_party_account));
    CHECK(test, bench_fold_text(77, BOOKS_TEXT_NAME, "Somebody"));
    CHECK(test, bench_fold_text(0, BOOKS_TEXT_NAME, "Somebody"));
    CHECK(test, bench_fold_text(TEXT_LINE, 4, "Somebody"));
    CHECK(test, bench_fold_text(TEXT_LINE, BOOKS_TEXT_NAME, ""));
    CHECK_EQ_U64(test, bench_book()->n_refused, 5);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), TEXT_LINE, BOOKS_TEXT_PARTY_ACCOUNT).len, 0);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), TEXT_LINE)->text_missing, BOOKS_MISSING_NAME);
}

static void t_a_line_fact_whose_texts_do_not_match_keeps_them_missing(ctest_t *test) {
    books_bankbook_line_set line;
    CHECK(test, bankbook_bench_open_direct());
    CHECK(test, bench_october());
    line = *bankbook_line_of(bench_book(), 1);
    line.line = 4;
    line.name_len = 5;
    line.reference_len = 3;
    CHECK(test, bench_fold_line(&line, "Sellr"));
    CHECK_EQ_U64(test, bench_book()->n_lines, 4);
    CHECK_EQ_U64(test, bench_book()->n_refused, 1);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->text_missing, BOOKS_MISSING_NAME | BOOKS_MISSING_REFERENCE);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 4)->name_len, 0);
    CHECK_EQ_U64(test, bench_book()->pool_used, 0);
    CHECK(test, bench_fold_text(4, BOOKS_TEXT_REFERENCE, "Ref"));
    CHECK(test, text_is(4, BOOKS_TEXT_REFERENCE, "Ref"));
}

CTEST_SUITE("bankbook_text",
    {"texts_arrive_whole_with_the_line_and_read_back", t_texts_arrive_whole_with_the_line_and_read_back},
    {"a_text_set_fills_a_missing_text_once", t_a_text_set_fills_a_missing_text_once},
    {"a_text_set_the_fold_cannot_place_is_counted_as_refused",
     t_a_text_set_the_fold_cannot_place_is_counted_as_refused},
    {"a_line_fact_whose_texts_do_not_match_keeps_them_missing",
     t_a_line_fact_whose_texts_do_not_match_keeps_them_missing})
