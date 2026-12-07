#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

static void t_a_cancelled_request_unlink_text_differs_from_the_old_one(ctest_t *test) {
    ivcase_new_check_held(test, "held_text", "old: 6 0 Unlinked invoice 1; it was unpaid; request 1 was cancelled.",
                          "new: 6 0 Unlinked invoice 1; it was unpaid; its payment request was cancelled.");
}

CTEST_SUITE("invoices_new_held_text",
            {"a_cancelled_request_unlink_text_differs_from_the_old_one", t_a_cancelled_request_unlink_text_differs_from_the_old_one})
