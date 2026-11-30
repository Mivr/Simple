#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

static wlfx_run_t g_run;

static const char k_shared_iban[] = "BG95EXMP12341012345678";

static unsigned put(unsigned number, unsigned prev, const char *iban, uint8_t flags) {
    wallet_beneficiary_t beneficiary = wlfx_beneficiary(number, prev, iban);
    beneficiary.flags = flags;
    return wlfx_put_beneficiary(&g_run, &beneficiary);
}

static unsigned named(unsigned number, const char *friendly, const char *name) {
    return wlfx_put_name(&g_run, number, WALLET_NAME_FRIENDLY, friendly) +
           wlfx_put_name(&g_run, number, WALLET_NAME_BENEFICIARY, name);
}

static bool build(void) {
    unsigned facts;
    wlfx_reset(&g_run);
    facts = put(1, 0, wlfx_iban(1), 0) + put(2, 1, k_shared_iban, WALLET_BENEFICIARY_ARCHIVED);
    facts += put(3, 2, k_shared_iban, 0) + put(4, 3, k_shared_iban, 0) + put(5, 4, wlfx_iban(5), 0);
    facts += named(1, "Sound rental", "Example Audio Ltd") + named(2, "Ice supplier", "Old Ice Ltd");
    facts += named(3, "Ice supplier", "Example Ice Ltd") + named(4, "Ice supplier", "Example Ice Ltd");
    facts += wlfx_put_name(&g_run, 5, WALLET_NAME_BENEFICIARY, "Zeta Cleaning");
    return facts == 14;
}

static unsigned number_of(const wallet_payee_t *payee) { return payee == NULL ? 0 : payee->account[1]; }

static void t_payees_sort_by_friendly_name_then_name_then_id(ctest_t *t) {
    const wallet_payee_t *listed[8];
    CHECK(t, build());
    CHECK_EQ_U64(t, wallet_payees(&g_run.slice, false, listed, 8), 4);
    CHECK_EQ_U64(t, number_of(listed[0]), 5);
    CHECK_EQ_U64(t, number_of(listed[1]), 3);
    CHECK_EQ_U64(t, number_of(listed[2]), 4);
    CHECK_EQ_U64(t, number_of(listed[3]), 1);
}

static void t_archived_payees_are_listed_only_when_asked(ctest_t *t) {
    const wallet_payee_t *listed[8];
    CHECK(t, build());
    CHECK_EQ_U64(t, wallet_payees(&g_run.slice, true, listed, 8), 5);
    CHECK_EQ_U64(t, number_of(listed[1]), 3);
    CHECK_EQ_U64(t, number_of(listed[3]), 2);
}

static void t_gone_payees_are_never_listed(ctest_t *t) {
    const wallet_payee_t *listed[8];
    static const unsigned kept[] = {1, 5};
    CHECK(t, build());
    CHECK_EQ_U64(t, wlfx_pull(&g_run, kept, 2), 3);
    CHECK_EQ_U64(t, wallet_payees(&g_run.slice, true, listed, 8), 2);
    CHECK_EQ_U64(t, number_of(listed[0]), 5);
    CHECK_EQ_U64(t, number_of(listed[1]), 1);
}

static void t_a_small_cap_keeps_the_first_in_order(ctest_t *t) {
    const wallet_payee_t *listed[2];
    CHECK(t, build());
    CHECK_EQ_U64(t, wallet_payees(&g_run.slice, true, listed, 2), 2);
    CHECK_EQ_U64(t, number_of(listed[0]), 5);
    CHECK_EQ_U64(t, number_of(listed[1]), 3);
    CHECK_EQ_U64(t, wallet_payees(&g_run.slice, true, listed, 0), 0);
    CHECK_EQ_U64(t, wallet_payees(NULL, true, listed, 2), 0);
    CHECK_EQ_U64(t, wallet_payees(&g_run.slice, true, NULL, 2), 0);
}

static void t_by_iban_prefers_the_first_not_archived_by_id(ctest_t *t) {
    core_str_t shared = core_str_from_cstr(k_shared_iban);
    CHECK(t, build());
    CHECK_EQ_U64(t, number_of(wallet_payee_by_iban(&g_run.slice, shared)), 3);
    CHECK_EQ_U64(t, put(4, 2, k_shared_iban, 0), 1);
    CHECK_EQ_U64(t, number_of(wallet_payee_by_iban(&g_run.slice, shared)), 4);
    CHECK_EQ_U64(t, put(5, 2, wlfx_iban(5), 0), 1);
    CHECK_EQ_U64(t, number_of(wallet_payee_by_iban(&g_run.slice, shared)), 2);
}

static void t_by_iban_skips_gone_and_refuses_empty_or_null(ctest_t *t) {
    core_str_t empty = {k_shared_iban, 0};
    CHECK(t, build());
    CHECK_EQ_U64(t, wlfx_pull(&g_run, NULL, 0), 5);
    CHECK(t, wallet_payee_by_iban(&g_run.slice, core_str_from_cstr(k_shared_iban)) == NULL);
    CHECK(t, wallet_payee_by_iban(&g_run.slice, empty) == NULL);
    CHECK(t, wallet_payee_by_iban(NULL, core_str_from_cstr(k_shared_iban)) == NULL);
    CHECK(t, wallet_payee_by_iban(&g_run.slice, core_str_from_cstr("BG95EXMP1234101234567")) == NULL);
}

static void t_payee_lookup_finds_gone_records_and_refuses_null(ctest_t *t) {
    uint8_t unknown[CLUB_ID_BYTES];
    CHECK(t, build());
    CHECK_EQ_U64(t, wlfx_pull(&g_run, NULL, 0), 5);
    CHECK_EQ_U64(t, number_of(wlfx_payee(&g_run, 4)), 4);
    wlfx_account(unknown, 6);
    CHECK(t, wallet_payee(&g_run.slice, unknown) == NULL);
    CHECK(t, wallet_payee(NULL, unknown) == NULL);
    CHECK(t, wallet_payee(&g_run.slice, NULL) == NULL);
}

static void t_text_selectors_give_the_stored_texts_and_empty_for_null(ctest_t *t) {
    const wallet_payee_t *payee;
    CHECK(t, build());
    payee = wlfx_payee(&g_run, 1);
    CHECK(t, wlfx_is(wallet_payee_friendly(payee), "Sound rental"));
    CHECK(t, wlfx_is(wallet_payee_name(payee), "Example Audio Ltd"));
    CHECK(t, wlfx_is(wallet_payee_iban(payee), "DE40000011112222333344"));
    CHECK_EQ_U64(t, wallet_payee_name(NULL).len, 0);
    CHECK_EQ_U64(t, wallet_payee_friendly(NULL).len, 0);
    CHECK_EQ_U64(t, wallet_payee_iban(NULL).len, 0);
}

CTEST_SUITE("wallet_select",
    {"payees_sort_by_friendly_name_then_name_then_id", t_payees_sort_by_friendly_name_then_name_then_id},
    {"archived_payees_are_listed_only_when_asked", t_archived_payees_are_listed_only_when_asked},
    {"gone_payees_are_never_listed", t_gone_payees_are_never_listed},
    {"a_small_cap_keeps_the_first_in_order", t_a_small_cap_keeps_the_first_in_order},
    {"by_iban_prefers_the_first_not_archived_by_id", t_by_iban_prefers_the_first_not_archived_by_id},
    {"by_iban_skips_gone_and_refuses_empty_or_null", t_by_iban_skips_gone_and_refuses_empty_or_null},
    {"payee_lookup_finds_gone_records_and_refuses_null", t_payee_lookup_finds_gone_records_and_refuses_null},
    {"text_selectors_give_the_stored_texts_and_empty_for_null",
     t_text_selectors_give_the_stored_texts_and_empty_for_null})
