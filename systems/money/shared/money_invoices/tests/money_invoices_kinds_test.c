#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

static bool kind_is(uint8_t kind, const char *word) {
    core_str_t named = money_invoices_kind_name(kind);
    return named.ptr != NULL && named.len == strlen(word) && memcmp(named.ptr, word, named.len) == 0;
}

static void t_the_four_kinds_have_their_names(ctest_t *test) {
    CHECK(test, kind_is(INVOICES_KIND_INVOICE, "invoice"));
    CHECK(test, kind_is(INVOICES_KIND_CREDIT_NOTE, "credit_note"));
    CHECK(test, kind_is(INVOICES_KIND_DEBIT_NOTE, "debit_note"));
    CHECK(test, kind_is(INVOICES_KIND_PROFORMA, "proforma"));
}

static void t_kind_zero_has_no_name(ctest_t *test) {
    core_str_t named = money_invoices_kind_name(0);
    CHECK(test, named.ptr == NULL);
    CHECK_EQ_U64(test, named.len, 0);
}

static void t_every_kind_past_the_table_has_no_name(ctest_t *test) {
    for (uint32_t kind = INVOICES_KIND_PROFORMA + 1u; kind < 256u; kind++) {
        core_str_t named = money_invoices_kind_name((uint8_t)kind);
        CHECK(test, named.ptr == NULL);
        CHECK_EQ_U64(test, named.len, 0);
    }
}

static void t_every_kind_from_zero_to_255_is_named_or_empty(ctest_t *test) {
    for (uint32_t kind = 0; kind < 256u; kind++) {
        bool in_table = kind >= INVOICES_KIND_INVOICE && kind <= INVOICES_KIND_PROFORMA;
        CHECK_EQ_U64(test, money_invoices_kind_name((uint8_t)kind).len > 0u, in_table);
    }
}

CTEST_SUITE("money_invoices_kinds",
    {"the_four_kinds_have_their_names", t_the_four_kinds_have_their_names},
    {"kind_zero_has_no_name", t_kind_zero_has_no_name},
    {"every_kind_past_the_table_has_no_name", t_every_kind_past_the_table_has_no_name},
    {"every_kind_from_zero_to_255_is_named_or_empty", t_every_kind_from_zero_to_255_is_named_or_empty})
