#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/books/tests/books_build.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_invoices_view.h"
#include "tools/convert/books/tests/books_kit.h"

enum { PENDING_PROBLEMS = 68, ARRIVED_PROBLEMS = 4 };

typedef struct code_case {
    const char *eik;
    const char *bic;
} code_case;

static invoices_view old_view;
static invoices_view new_view;
static convert_report report;

static convert_rc convert_case(ctest_t *test, code_case given) {
    build_texts texts = {"Supplier", "INV-1", NULL, NULL, given.eik, given.bic, NULL};
    uint64_t size = 0;
    const unsigned char *log;
    convert_rc result;
    CHECK(test, convert_books_kit_reset());
    build_file(1, 1, "invoices/one.pdf", "drive-one");
    build_reading(1, 1, &texts);
    log = convert_books_kit_log_bytes(&size);
    old_invoices_load(log, size);
    old_invoices_view_of(1, &old_view);
    memset(&report, 0, sizeof report);
    result = kit_direct_convert(&report);
    if (result == CONVERT_OK) new_invoices_load(kit_direct_read());
    if (result == CONVERT_OK) new_invoices_view_of(1, &new_view);
    return result;
}

static void stays_pending(ctest_t *test, code_case given, const char *field) {
    CHECK_EQ_I64(test, convert_case(test, given), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, field);
    CHECK_EQ_U64(test, old_view.problems, PENDING_PROBLEMS);
}

static void arrives(ctest_t *test, code_case given) {
    CHECK_EQ_I64(test, convert_case(test, given), CONVERT_OK);
    CHECK_EQ_U64(test, old_view.problems, ARRIVED_PROBLEMS);
    CHECK_EQ_U64(test, new_view.problems, ARRIVED_PROBLEMS);
    CHECK(test, memcmp(&old_view, &new_view, sizeof old_view) == 0);
}

static void t_a_lower_case_bic_never_arrives(ctest_t *test) {
    stays_pending(test, (code_case){NULL, "abcd"}, "bic_never_arrived");
    stays_pending(test, (code_case){NULL, "deutdeff"}, "bic_never_arrived");
}

static void t_a_bic_of_the_old_shape_arrives(ctest_t *test) {
    arrives(test, (code_case){NULL, "DEUTDEFF"});
    arrives(test, (code_case){NULL, "DEUTDEFF500"});
}

static void t_an_eik_of_another_shape_never_arrives(ctest_t *test) {
    stays_pending(test, (code_case){"abcd", NULL}, "eik_never_arrived");
    stays_pending(test, (code_case){"1234567890", NULL}, "eik_never_arrived");
    stays_pending(test, (code_case){"12121212a", NULL}, "eik_never_arrived");
}

static void t_an_eik_of_the_old_shape_arrives(ctest_t *test) {
    arrives(test, (code_case){"121212121", NULL});
}

CTEST_SUITE("books_convert_codes", {"a_lower_case_bic_never_arrives", t_a_lower_case_bic_never_arrives},
            {"a_bic_of_the_old_shape_arrives", t_a_bic_of_the_old_shape_arrives},
            {"an_eik_of_another_shape_never_arrives", t_an_eik_of_another_shape_never_arrives},
            {"an_eik_of_the_old_shape_arrives", t_an_eik_of_the_old_shape_arrives})
