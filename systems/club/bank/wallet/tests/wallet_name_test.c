#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

static wlfx_run_t g_run;
static wallet_slice_t g_replayed;
static const unsigned k_two[] = {1, 2};

static bool start(void) {
    wlfx_reset(&g_run);
    return wlfx_pull(&g_run, k_two, 2) == 2;
}

static uint8_t refused_with(wallet_name_t name) {
    if (!start()) return 0;
    if (wlfx_submit(&g_run, WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name) != 1) return 0;
    if (wlfx_fact_type(&g_run, 0) != WALLET_REJECTED) return 0;
    return wlfx_reason(&g_run);
}

static wallet_name_t ice(void) { return wlfx_name(1, WALLET_NAME_BENEFICIARY, "Example Ice Ltd"); }

static unsigned put(wallet_name_t name) { return wlfx_submit(&g_run, WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name); }

static void t_a_field_other_than_name_or_friendly_is_bad_field(ctest_t *t) {
    wallet_name_t name = ice();
    name.field = 0;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
    name.field = 3;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
}

static void t_flags_above_cut_a_long_len_or_reserved_is_bad_field(ctest_t *t) {
    wallet_name_t name = ice();
    name.flags = 2;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.len = WALLET_NAME_MAX + 1;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.reserved = 1;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
}

static void t_bytes_after_len_or_a_control_byte_is_bad_field(ctest_t *t) {
    wallet_name_t name = ice();
    name.text[40] = 'Z';
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.text[3] = 0x1f;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
    name = ice();
    name.text[0] = 0;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
}

static void t_a_name_for_an_unknown_id_is_unknown_after_the_field_checks(ctest_t *t) {
    wallet_name_t name = wlfx_name(9, WALLET_NAME_FRIENDLY, "Sound rental");
    wallet_rejected_t rejected;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_UNKNOWN);
    rejected = wlfx_rejected(&g_run);
    CHECK_EQ_MEM(t, rejected.record, sizeof rejected.record, name.account, sizeof name.account);
    CHECK_EQ_U64(t, rejected.command, WALLET_PUT_BENEFICIARY_NAME);
    name.field = 7;
    CHECK_EQ_U64(t, refused_with(name), WALLET_REJECT_BAD_FIELD);
}

static void t_both_names_are_set_and_the_same_again_gives_nothing(ctest_t *t) {
    const wallet_payee_t *payee;
    CHECK(t, start());
    CHECK_EQ_U64(t, put(ice()), 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_BENEFICIARY_NAMED);
    CHECK_EQ_U64(t, wlfx_put_name(&g_run, 1, WALLET_NAME_FRIENDLY, "Ice supplier"), 1);
    CHECK_EQ_U64(t, put(ice()), 0);
    CHECK_EQ_U64(t, wlfx_put_name(&g_run, 1, WALLET_NAME_FRIENDLY, "Ice supplier"), 0);
    payee = wlfx_payee(&g_run, 1);
    CHECK(t, wlfx_is(wallet_payee_name(payee), "Example Ice Ltd"));
    CHECK(t, wlfx_is(wallet_payee_friendly(payee), "Ice supplier"));
    CHECK(t, wlfx_is(wallet_payee_name(wlfx_payee(&g_run, 2)), ""));
    CHECK_EQ_U64(t, payee->flags, 0);
}

static void t_a_changed_text_replaces_the_old_one_whole(ctest_t *t) {
    const wallet_payee_t *payee;
    CHECK(t, start());
    CHECK_EQ_U64(t, put(ice()), 1);
    CHECK_EQ_U64(t, wlfx_put_name(&g_run, 1, WALLET_NAME_BENEFICIARY, "Ice Co"), 1);
    payee = wlfx_payee(&g_run, 1);
    CHECK(t, wlfx_is(wallet_payee_name(payee), "Ice Co"));
    CHECK(t, wallet_payee_name(payee).ptr[6] == 0 && payee->name[10] == 0);
    CHECK_EQ_U64(t, wlfx_put_name(&g_run, 1, WALLET_NAME_BENEFICIARY, ""), 1);
    CHECK(t, wlfx_is(wallet_payee_name(payee), ""));
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_a_cut_name_sets_its_own_cut_flag_and_a_whole_one_clears_it(ctest_t *t) {
    wallet_name_t name = wlfx_name(2, WALLET_NAME_FRIENDLY, "A very long friendly name cut by the adapter at 52 b");
    CHECK(t, start());
    name.flags = WALLET_NAME_FLAG_CUT;
    CHECK_EQ_U64(t, put(name), 1);
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->flags, WALLET_BENEFICIARY_FRIENDLY_CUT);
    name.field = WALLET_NAME_BENEFICIARY;
    CHECK_EQ_U64(t, put(name), 1);
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->flags, WALLET_BENEFICIARY_FRIENDLY_CUT | WALLET_BENEFICIARY_NAME_CUT);
    name.flags = 0;
    CHECK_EQ_U64(t, put(name), 1);
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->flags, WALLET_BENEFICIARY_FRIENDLY_CUT);
    CHECK_EQ_U64(t, put(name), 0);
    CHECK_EQ_U64(t, wallet_payee_name(wlfx_payee(&g_run, 2)).len, WALLET_NAME_MAX);
}

static void t_utf8_text_and_a_gone_beneficiary_are_accepted(ctest_t *t) {
    static const char cyrillic[] = "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xbc\xd0\xb5\xd1\x80";
    CHECK(t, start());
    CHECK_EQ_U64(t, wlfx_pull(&g_run, NULL, 0), 2);
    CHECK_EQ_U64(t, wlfx_put_name(&g_run, 2, WALLET_NAME_BENEFICIARY, cyrillic), 1);
    CHECK(t, wlfx_is(wallet_payee_name(wlfx_payee(&g_run, 2)), cyrillic));
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->flags, WALLET_BENEFICIARY_GONE);
}

static void t_a_returning_beneficiary_keeps_its_names_and_cut_flags(ctest_t *t) {
    wallet_name_t name = wlfx_name(1, WALLET_NAME_FRIENDLY, "Ice suppl");
    const wallet_payee_t *payee;
    CHECK(t, start());
    name.flags = WALLET_NAME_FLAG_CUT;
    CHECK_EQ_U64(t, put(name), 1);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, NULL, 0), 2);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_two, 2), 2);
    payee = wlfx_payee(&g_run, 1);
    CHECK_EQ_U64(t, payee->flags, WALLET_BENEFICIARY_FRIENDLY_CUT);
    CHECK(t, wlfx_is(wallet_payee_friendly(payee), "Ice suppl"));
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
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
