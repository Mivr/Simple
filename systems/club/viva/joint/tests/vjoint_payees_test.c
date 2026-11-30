#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum {
    SEEDED_PAYEES = 4,
    NEW_PAYEE = VJ_FIRST_PAYEE + 10,
    BROKEN_PAYEE = VJ_FIRST_PAYEE + 11,
    RAISED_CENTS = 515000,
    WALLETS_PER_HOUR = 3600 / VIVA_WALLETS_S
};

static bool opened(void) {
    if (!vj_open()) return false;
    vj_seed_week();
    vj_seed_wallets();
    vj_seed_payees();
    (void)vj_ticks(VJ_NOW, VJ_NOW + 2 * VJ_MINUTE);
    return true;
}

static size_t listed(void) {
    static const wallet_payee_t *payees[WALLET_BENEFICIARIES_CAP];
    return wallet_payees(vj_wallet(), true, payees, WALLET_BENEFICIARIES_CAP);
}

static bool gone(uint32_t number) {
    const wallet_payee_t *payee = vj_mirrored_payee(number);
    return payee == NULL || (payee->flags & WALLET_BENEFICIARY_GONE) != 0;
}

static void t_the_first_list_is_mirrored_whole(ctest_t *test) {
    const wallet_payee_t *archived;
    const wallet_payee_t *long_name;
    CHECK(test, opened());
    CHECK_EQ_U64(test, vj_payee_mismatches(true), 0);
    CHECK_EQ_U64(test, listed(), SEEDED_PAYEES);
    archived = vj_mirrored_payee(VJ_FIRST_PAYEE + 2u);
    long_name = vj_mirrored_payee(VJ_FIRST_PAYEE + 3u);
    CHECK(test, archived != NULL && (archived->flags & WALLET_BENEFICIARY_ARCHIVED) != 0);
    CHECK(test, long_name != NULL && (long_name->flags & WALLET_BENEFICIARY_NAME_CUT) != 0);
    CHECK(test, vj_quiet());
}

static void t_beneficiaries_follow_the_outside_list(ctest_t *test) {
    CHECK(test, opened());
    (void)vj_add_payee(NEW_PAYEE, "BG92QQQQ00003434565678", "Invented Cleaning Crew", "Cleaning");
    memcpy(vj_payee_of(VJ_FIRST_PAYEE)->friendly, "Bar stock", sizeof "Bar stock");
    vj_payee_of(VJ_FIRST_PAYEE + 1u)->archived = true;
    vj_payee_of(VJ_FIRST_PAYEE + 3u)->removed = true;
    vj_sync_now();
    (void)vj_ticks(VJ_NOW + 3 * VJ_MINUTE, VJ_NOW + 4 * VJ_MINUTE);
    CHECK_EQ_U64(test, vj_payee_mismatches(true), 0);
    CHECK(test, gone(VJ_FIRST_PAYEE + 3u));
    CHECK(test, !gone(NEW_PAYEE));
    CHECK(test, vj_quiet());
}

static void t_a_broken_row_withholds_the_end_of_the_list(ctest_t *test) {
    vj_payee_t *broken;
    uint32_t highest = VJ_FIRST_PAYEE + 3u;
    CHECK(test, opened());
    broken = vj_add_payee(BROKEN_PAYEE, "BG00QQQQ00009999999999", "Invented Broken Account", "");
    CHECK(test, broken != NULL);
    broken->broken = true;
    vj_payee_of(highest)->removed = true;
    vj_sync_now();
    (void)vj_ticks(VJ_NOW + 3 * VJ_MINUTE, VJ_NOW + 4 * VJ_MINUTE);
    CHECK_EQ_U64(test, vj_payee_mismatches(false), 0);
    CHECK(test, !gone(highest));
    CHECK_EQ_U64(test, vj_sync()->skipped, 2);
    memcpy(broken->iban, "BG92QQQQ00003434565678", sizeof "BG92QQQQ00003434565678");
    broken->broken = false;
    vj_sync_now();
    (void)vj_ticks(VJ_NOW + 5 * VJ_MINUTE, VJ_NOW + 6 * VJ_MINUTE);
    CHECK(test, gone(highest));
    CHECK(test, !gone(BROKEN_PAYEE));
    CHECK_EQ_U64(test, vj_payee_mismatches(true), 0);
    CHECK(test, vj_quiet());
}

static bool mirrored_with_iban(uint32_t number, const char *iban) {
    const wallet_payee_t *payee = vj_mirrored_payee(number);
    core_str_t expected = {iban, strlen(iban)};
    return payee != NULL && core_str_eq(wallet_payee_iban(payee), expected);
}

static void t_a_malformed_row_in_the_middle_marks_nobody_gone(ctest_t *test) {
    static const char kept_iban[] = "BG98QQQQ00004444555566";
    vj_payee_t *malformed;
    uint32_t skipped_before;
    CHECK(test, opened());
    skipped_before = vj_sync()->skipped;
    malformed = vj_payee_of(VJ_FIRST_PAYEE + 1u);
    CHECK(test, malformed != NULL && strcmp(malformed->iban, kept_iban) == 0);
    memcpy(malformed->iban, "BG00QQQQ00004444555566", sizeof kept_iban);
    vj_sync_now();
    (void)vj_ticks(VJ_NOW + 3 * VJ_MINUTE, VJ_NOW + 4 * VJ_MINUTE);
    CHECK_EQ_U64(test, vj_sync()->skipped, skipped_before + 1u);
    CHECK(test, !gone(VJ_FIRST_PAYEE + 1u));
    CHECK(test, mirrored_with_iban(VJ_FIRST_PAYEE + 1u, kept_iban));
    CHECK_EQ_U64(test, listed(), SEEDED_PAYEES);
    memcpy(malformed->iban, kept_iban, sizeof kept_iban);
    CHECK_EQ_U64(test, vj_payee_mismatches(true), 0);
    vj_sync_now();
    (void)vj_ticks(VJ_NOW + 5 * VJ_MINUTE, VJ_NOW + 6 * VJ_MINUTE);
    CHECK_EQ_U64(test, vj_payee_mismatches(true), 0);
    CHECK_EQ_U64(test, listed(), SEEDED_PAYEES);
    CHECK(test, vj_quiet());
}

static void t_balances_follow_every_quarter_hour(ctest_t *test) {
    const wallet_balance_t *primary;
    CHECK(test, opened());
    primary = wallet_primary(vj_wallet(), VIVA_CURRENCY_EUR);
    CHECK(test, primary != NULL && primary->wallet == VJ_PRIMARY_WALLET);
    CHECK_EQ_I64(test, primary->amount_cents, vj_viva.wallets[0].amount_cents);
    CHECK_EQ_I64(test, primary->overdraft_cents, 0);
    vj_viva.wallets[0].amount_cents = RAISED_CENTS;
    (void)vj_ticks(VJ_NOW + 2 * VJ_MINUTE, VJ_NOW + VJ_HOUR);
    primary = wallet_primary(vj_wallet(), VIVA_CURRENCY_EUR);
    CHECK(test, primary != NULL && primary->amount_cents == RAISED_CENTS);
    CHECK_EQ_U64(test, vj_exchanges_between(VJ_PATH_WALLETS, VJ_NOW, VJ_NOW + VJ_HOUR), WALLETS_PER_HOUR);
    CHECK_EQ_U64(test, vj_exchanges_between(VJ_PATH_PAYEES, VJ_NOW, VJ_NOW + VJ_HOUR), 1);
    CHECK(test, vj_quiet());
}

CTEST_SUITE("vjoint_payees", {"the_first_list_is_mirrored_whole", t_the_first_list_is_mirrored_whole},
            {"beneficiaries_follow_the_outside_list", t_beneficiaries_follow_the_outside_list},
            {"a_broken_row_withholds_the_end_of_the_list", t_a_broken_row_withholds_the_end_of_the_list},
            {"a_malformed_row_in_the_middle_marks_nobody_gone", t_a_malformed_row_in_the_middle_marks_nobody_gone},
            {"balances_follow_every_quarter_hour", t_balances_follow_every_quarter_hour})
