#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_an_invalid_iban_is_kept_by_the_old_dump_and_blank_in_the_new_one(ctest_t *test) {
    ivcase_new_check_held(test, "held_iban", "old: invoices.record id=1 seen=1796119200 modified=0 decided=0 issued_day=0 tax_day=0",
                          "new: invoices.record id=1 seen=1796119200 modified=0 decided=0 issued_day=0 tax_day=0");
}

CTEST_SUITE("invoices_new_held_iban",
            {"an_invalid_iban_is_kept_by_the_old_dump_and_blank_in_the_new_one", t_an_invalid_iban_is_kept_by_the_old_dump_and_blank_in_the_new_one})
