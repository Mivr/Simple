#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"
#include "systems/money/bank/wallet/tests/wallet_direct.h"

static const unsigned two[] = {1, 2};

static bool start(void) {
    return wallet_bench_open() && bench_pull(two, 2) == 2;
}

static uint8_t refused_with(bank_wallet_name name) {
    if (bench_put_name_of(&name) != 1 || wallet_bench_kind(0) != BANK_WALLET_REJECTED) return 0;
    return wallet_bench_reason();
}

static bool direct_refused(const bank_wallet_name *name, uint8_t reason) {
    direct_call call = {.kind = BANK_WALLET_PUT_BENEFICIARY_NAME, .payload = name, .payload_bytes = sizeof *name,
                        .book = wallet_bench_book()};
    return direct_only_rejected(wallet_direct_run(&call), BANK_WALLET_COMMAND_PUT_BENEFICIARY_NAME, reason);
}

static bank_wallet_name ice(void) {
    return bench_name(1, BANK_NAME_BENEFICIARY, "Example Ice Ltd");
}

static void t_a_field_other_than_name_or_friendly_is_bad_field(ctest_t *test) {
    bank_wallet_name name = ice();
    CHECK(test, start());
    name.field = 0;
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
    name.field = 3;
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
}

static void t_flags_above_cut_a_long_len_or_reserved_is_bad_field(ctest_t *test) {
    bank_wallet_name name = ice();
    CHECK(test, start());
    name.flags = 2;
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.len = BANK_NAME_MAX + 1;
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.reserved = 1;
    CHECK(test, direct_refused(&name, BANK_WALLET_REJECT_BAD_FIELD));
    CHECK_EQ_I64(test, wallet_bench_send(BANK_WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name), EVTEST_INVALID);
}

static void t_bytes_after_len_or_a_control_byte_is_bad_field(ctest_t *test) {
    bank_wallet_name name = ice();
    CHECK(test, start());
    name.text[40] = 'Z';
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.text[3] = 0x1f;
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.text[0] = 0;
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
}

static void t_a_name_for_an_unknown_id_is_unknown_after_the_field_checks(ctest_t *test) {
    bank_wallet_name name = bench_name(9, BANK_NAME_FRIENDLY, "Sound rental");
    bank_wallet_rejected rejected;
    CHECK(test, start());
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_UNKNOWN);
    rejected = wallet_bench_rejected();
    CHECK_EQ_MEM(test, rejected.record, sizeof rejected.record, name.account, sizeof name.account);
    CHECK_EQ_U64(test, rejected.command, BANK_WALLET_COMMAND_PUT_BENEFICIARY_NAME);
    name.field = 7;
    CHECK_EQ_U64(test, refused_with(name), BANK_WALLET_REJECT_BAD_FIELD);
}

static void t_both_names_are_set_and_the_same_again_gives_nothing(ctest_t *test) {
    bank_wallet_name given = ice();
    const wallet_payee *payee;
    CHECK(test, start());
    CHECK_EQ_U64(test, bench_put_name_of(&given), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BENEFICIARY_NAMED);
    CHECK_EQ_U64(test, bench_put_name(1, BANK_NAME_FRIENDLY, "Ice supplier"), 1);
    CHECK_EQ_U64(test, bench_put_name_of(&given), 0);
    CHECK_EQ_U64(test, bench_put_name(1, BANK_NAME_FRIENDLY, "Ice supplier"), 0);
    payee = bench_payee(1);
    CHECK(test, wallet_bench_is(wallet_payee_name(payee), "Example Ice Ltd"));
    CHECK(test, wallet_bench_is(wallet_payee_friendly(payee), "Ice supplier"));
    CHECK(test, wallet_bench_is(wallet_payee_name(bench_payee(2)), ""));
    CHECK_EQ_U64(test, payee->flags, 0);
}

static void t_a_changed_text_replaces_the_old_one_whole(ctest_t *test) {
    bank_wallet_name given = ice();
    const wallet_payee *payee;
    CHECK(test, start());
    CHECK_EQ_U64(test, bench_put_name_of(&given), 1);
    CHECK_EQ_U64(test, bench_put_name(1, BANK_NAME_BENEFICIARY, "Ice Co"), 1);
    payee = bench_payee(1);
    CHECK(test, wallet_bench_is(wallet_payee_name(payee), "Ice Co"));
    CHECK(test, wallet_payee_name(payee).ptr[6] == 0 && payee->name[10] == 0);
    CHECK_EQ_U64(test, bench_put_name(1, BANK_NAME_BENEFICIARY, ""), 1);
    CHECK(test, wallet_bench_is(wallet_payee_name(payee), ""));
    CHECK(test, bench_refold_same());
}

static void t_a_cut_name_sets_its_own_cut_flag_and_a_whole_one_clears_it(ctest_t *test) {
    bank_wallet_name name = bench_name(2, BANK_NAME_FRIENDLY, "A very long friendly name cut by the adapter at 52 b");
    CHECK(test, start());
    name.flags = BANK_NAME_CUT;
    CHECK_EQ_U64(test, bench_put_name_of(&name), 1);
    CHECK_EQ_U64(test, bench_payee(2)->flags, BANK_BENEFICIARY_FRIENDLY_CUT);
    name.field = BANK_NAME_BENEFICIARY;
    CHECK_EQ_U64(test, bench_put_name_of(&name), 1);
    CHECK_EQ_U64(test, bench_payee(2)->flags, BANK_BENEFICIARY_FRIENDLY_CUT | BANK_BENEFICIARY_NAME_CUT);
    name.flags = 0;
    CHECK_EQ_U64(test, bench_put_name_of(&name), 1);
    CHECK_EQ_U64(test, bench_payee(2)->flags, BANK_BENEFICIARY_FRIENDLY_CUT);
    CHECK_EQ_U64(test, bench_put_name_of(&name), 0);
    CHECK_EQ_U64(test, wallet_payee_name(bench_payee(2)).len, BANK_NAME_MAX);
}

static void t_utf8_text_and_a_gone_beneficiary_are_accepted(ctest_t *test) {
    static const char cyrillic[] = "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xbc\xd0\xb5\xd1\x80";
    CHECK(test, start());
    CHECK_EQ_U64(test, bench_pull(NULL, 0), 2);
    CHECK_EQ_U64(test, bench_put_name(2, BANK_NAME_BENEFICIARY, cyrillic), 1);
    CHECK(test, wallet_bench_is(wallet_payee_name(bench_payee(2)), cyrillic));
    CHECK_EQ_U64(test, bench_payee(2)->flags, BANK_BENEFICIARY_GONE);
}

static void t_a_returning_beneficiary_keeps_its_names_and_cut_flags(ctest_t *test) {
    bank_wallet_name name = bench_name(1, BANK_NAME_FRIENDLY, "Ice suppl");
    const wallet_payee *payee;
    CHECK(test, start());
    name.flags = BANK_NAME_CUT;
    CHECK_EQ_U64(test, bench_put_name_of(&name), 1);
    CHECK_EQ_U64(test, bench_pull(NULL, 0), 2);
    CHECK_EQ_U64(test, bench_pull(two, 2), 2);
    payee = bench_payee(1);
    CHECK_EQ_U64(test, payee->flags, BANK_BENEFICIARY_FRIENDLY_CUT);
    CHECK(test, wallet_bench_is(wallet_payee_friendly(payee), "Ice suppl"));
    CHECK(test, bench_refold_same());
}

CTEST_SUITE("wallet_name",
    {"a_field_other_than_name_or_friendly_is_bad_field", t_a_field_other_than_name_or_friendly_is_bad_field},
    {"flags_above_cut_a_long_len_or_reserved_is_bad_field", t_flags_above_cut_a_long_len_or_reserved_is_bad_field},
    {"bytes_after_len_or_a_control_byte_is_bad_field", t_bytes_after_len_or_a_control_byte_is_bad_field},
    {"a_name_for_an_unknown_id_is_unknown_after_the_field_checks",
     t_a_name_for_an_unknown_id_is_unknown_after_the_field_checks},
    {"both_names_are_set_and_the_same_again_gives_nothing", t_both_names_are_set_and_the_same_again_gives_nothing},
    {"a_changed_text_replaces_the_old_one_whole", t_a_changed_text_replaces_the_old_one_whole},
    {"a_cut_name_sets_its_own_cut_flag_and_a_whole_one_clears_it",
     t_a_cut_name_sets_its_own_cut_flag_and_a_whole_one_clears_it},
    {"utf8_text_and_a_gone_beneficiary_are_accepted", t_utf8_text_and_a_gone_beneficiary_are_accepted},
    {"a_returning_beneficiary_keeps_its_names_and_cut_flags",
     t_a_returning_beneficiary_keeps_its_names_and_cut_flags})
