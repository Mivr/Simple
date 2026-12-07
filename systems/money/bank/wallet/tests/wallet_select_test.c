#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

static const char shared_iban[] = "BG95EXMP12341012345678";

static unsigned put(unsigned number, unsigned previous, const char *iban, uint8_t flags) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(number, previous, iban);
    beneficiary.flags = flags;
    return bench_put_beneficiary(&beneficiary);
}

static unsigned named(unsigned number, const char *friendly, const char *name) {
    return bench_put_name(number, BANK_NAME_FRIENDLY, friendly) + bench_put_name(number, BANK_NAME_BENEFICIARY, name);
}

static unsigned build_payees(void) {
    unsigned facts = put(1, 0, bench_iban(1), 0) + put(2, 1, shared_iban, BANK_BENEFICIARY_ARCHIVED);
    return facts + put(3, 2, shared_iban, 0) + put(4, 3, shared_iban, 0) + put(5, 4, bench_iban(5), 0);
}

static unsigned build_names(void) {
    unsigned facts = named(1, "Sound rental", "Example Audio Ltd") + named(2, "Ice supplier", "Old Ice Ltd");
    facts += named(3, "Ice supplier", "Example Ice Ltd") + named(4, "Ice supplier", "Example Ice Ltd");
    return facts + bench_put_name(5, BANK_NAME_BENEFICIARY, "Zeta Cleaning");
}

static bool build(void) {
    return wallet_bench_open() && build_payees() + build_names() == 14;
}

static unsigned number_of(const wallet_payee *payee) {
    return payee == NULL ? 0 : payee->account[1];
}

static void t_payees_sort_by_friendly_name_then_name_then_id(ctest_t *test) {
    const wallet_payee *listed[8];
    CHECK(test, build());
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), false, listed, 8), 4);
    CHECK_EQ_U64(test, number_of(listed[0]), 5);
    CHECK_EQ_U64(test, number_of(listed[1]), 3);
    CHECK_EQ_U64(test, number_of(listed[2]), 4);
    CHECK_EQ_U64(test, number_of(listed[3]), 1);
}

static void t_archived_payees_are_listed_only_when_asked(ctest_t *test) {
    const wallet_payee *listed[8];
    CHECK(test, build());
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), true, listed, 8), 5);
    CHECK_EQ_U64(test, number_of(listed[1]), 3);
    CHECK_EQ_U64(test, number_of(listed[3]), 2);
}

static void t_gone_payees_are_never_listed(ctest_t *test) {
    const wallet_payee *listed[8];
    static const unsigned kept[] = {1, 5};
    CHECK(test, build());
    CHECK_EQ_U64(test, bench_pull(kept, 2), 3);
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), true, listed, 8), 2);
    CHECK_EQ_U64(test, number_of(listed[0]), 5);
    CHECK_EQ_U64(test, number_of(listed[1]), 1);
}

static void t_a_small_cap_keeps_the_first_in_order(ctest_t *test) {
    const wallet_payee *listed[2];
    CHECK(test, build());
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), true, listed, 2), 2);
    CHECK_EQ_U64(test, number_of(listed[0]), 5);
    CHECK_EQ_U64(test, number_of(listed[1]), 3);
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), true, listed, 0), 0);
    CHECK_EQ_U64(test, wallet_payees(NULL, true, listed, 2), 0);
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), true, NULL, 2), 0);
}

static void t_by_iban_prefers_the_first_not_archived_by_id(ctest_t *test) {
    core_str_t shared = core_str_from_cstr(shared_iban);
    CHECK(test, build());
    CHECK_EQ_U64(test, number_of(wallet_payee_by_iban(wallet_bench_book(), shared)), 3);
    CHECK_EQ_U64(test, put(4, 2, shared_iban, 0), 1);
    CHECK_EQ_U64(test, number_of(wallet_payee_by_iban(wallet_bench_book(), shared)), 4);
    CHECK_EQ_U64(test, put(5, 2, bench_iban(5), 0), 1);
    CHECK_EQ_U64(test, number_of(wallet_payee_by_iban(wallet_bench_book(), shared)), 2);
}

static void t_by_iban_skips_gone_and_refuses_empty_or_null(ctest_t *test) {
    core_str_t empty = {shared_iban, 0};
    CHECK(test, build());
    CHECK_EQ_U64(test, bench_pull(NULL, 0), 5);
    CHECK(test, wallet_payee_by_iban(wallet_bench_book(), core_str_from_cstr(shared_iban)) == NULL);
    CHECK(test, wallet_payee_by_iban(wallet_bench_book(), empty) == NULL);
    CHECK(test, wallet_payee_by_iban(NULL, core_str_from_cstr(shared_iban)) == NULL);
    CHECK(test, wallet_payee_by_iban(wallet_bench_book(), core_str_from_cstr("BG95EXMP1234101234567")) == NULL);
}

static void t_payee_lookup_finds_gone_records_and_refuses_null(ctest_t *test) {
    uint8_t unknown[BANK_ID_BYTES];
    CHECK(test, build());
    CHECK_EQ_U64(test, bench_pull(NULL, 0), 5);
    CHECK_EQ_U64(test, number_of(bench_payee(4)), 4);
    wallet_bench_account(unknown, 6);
    CHECK(test, wallet_payee_find(wallet_bench_book(), unknown) == NULL);
    CHECK(test, wallet_payee_find(NULL, unknown) == NULL);
    CHECK(test, wallet_payee_find(wallet_bench_book(), NULL) == NULL);
}

static void t_text_selectors_give_the_stored_texts_and_empty_for_null(ctest_t *test) {
    const wallet_payee *payee;
    CHECK(test, build());
    payee = bench_payee(1);
    CHECK(test, wallet_bench_is(wallet_payee_friendly(payee), "Sound rental"));
    CHECK(test, wallet_bench_is(wallet_payee_name(payee), "Example Audio Ltd"));
    CHECK(test, wallet_bench_is(wallet_payee_iban(payee), "DE40000011112222333344"));
    CHECK_EQ_U64(test, wallet_payee_name(NULL).len, 0);
    CHECK_EQ_U64(test, wallet_payee_friendly(NULL).len, 0);
    CHECK_EQ_U64(test, wallet_payee_iban(NULL).len, 0);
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
