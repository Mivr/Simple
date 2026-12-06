#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/books/books_convert.h"
#include "tools/convert/books/old/old_books.h"
#include "tools/convert/books/old/old_invoices.h"

static const uint16_t STORED[] = {
    OLD_INVOICES_FILE_ADDED, OLD_INVOICES_READING_SET, OLD_INVOICES_CORRECTED, OLD_INVOICES_TEXT_SET, OLD_INVOICES_MARKED,
    OLD_INVOICES_PAYMENT_SET, OLD_INVOICES_REJECTED, OLD_BANKBOOK_ACCOUNT_SET, OLD_BANKBOOK_STATEMENT_SET, OLD_BANKBOOK_LINE_SET,
    OLD_BANKBOOK_TEXT_SET, OLD_BANKBOOK_REJECTED, OLD_BANKBOOK_VOIDED, OLD_RECON_MEMBER_ADDED, OLD_RECON_DISSOLVED,
    OLD_RECON_TEXT_SET, OLD_RECON_REJECTED, OLD_FISCAL_DEVICE_SET, OLD_FISCAL_REPORT_SET, OLD_FISCAL_REJECTED,
    OLD_MONTHEND_MARKED, OLD_MONTHEND_CLOSED, OLD_MONTHEND_REOPENED, OLD_MONTHEND_CLASS_SET, OLD_MONTHEND_REJECTED,
};

static void t_claims_every_old_stored_kind(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof STORED / sizeof STORED[0]; index++) CHECK(test, books_convert_claims(STORED[index]));
}

static void t_claims_nothing_else_in_the_families(ctest_t *test) {
    uint32_t claimed = 0;
    for (uint32_t type = 0x0E00; type < 0x1100; type++) {
        if (books_convert_claims((uint16_t)type)) claimed++;
    }
    CHECK_EQ_U64(test, claimed, sizeof STORED / sizeof STORED[0]);
    CHECK(test, !books_convert_claims(OLD_INVOICES_ADD_FILE));
    CHECK(test, !books_convert_claims(OLD_BANKBOOK_PUT_ACCOUNT));
}

static void t_old_layouts_have_the_vendored_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_invoices_file_t), 72);
    CHECK_EQ_U64(test, sizeof(old_invoices_reading_t), 72);
    CHECK_EQ_U64(test, sizeof(old_bankbook_line_t), 72);
    CHECK_EQ_U64(test, sizeof(old_monthend_close_t), 72);
}

CTEST_SUITE("books_convert_claims", {"claims_every_old_stored_kind", t_claims_every_old_stored_kind},
            {"claims_nothing_else_in_the_families", t_claims_nothing_else_in_the_families},
            {"old_layouts_have_the_vendored_sizes", t_old_layouts_have_the_vendored_sizes})
