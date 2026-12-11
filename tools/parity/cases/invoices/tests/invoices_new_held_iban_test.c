#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_an_invalid_iban_is_stored_and_dumped_on_both_sides(ctest_t *test) {
    ivcase_new_check_group(test, "held_iban");
}

CTEST_SUITE("invoices_new_held_iban", {"an_invalid_iban_is_stored_and_dumped_on_both_sides", t_an_invalid_iban_is_stored_and_dumped_on_both_sides})
