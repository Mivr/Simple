#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

static icash_session_t g_session;
static icash_session_t g_before;

static bool refused_unchanged(icash_session_t *session, const club_net_wanted_t *wanted, size_t cap) {
    club_request_t request;
    bool built;
    g_before = *session;
    memset(&request, 0x5A, sizeof request);
    built = icashfx_build_in(session, wanted, cap, &request);
    return !built && memcmp(&g_before, session, sizeof g_before) == 0 && ((const uint8_t *)&request)[0] == 0x5A &&
           ((const uint8_t *)&request)[sizeof request - 1u] == 0x5A;
}

static bool refused_op(uint16_t operation, const icash_arg_t *arg) {
    club_net_wanted_t wanted = icashfx_wanted(operation, arg);
    icashfx_session_open(&g_session);
    g_session.last_nonce = 5;
    return refused_unchanged(&g_session, &wanted, ICASHFX_SCRATCH_BYTES);
}

static bool refused_with(const char *key, const char *value) {
    icash_arg_t arg = icashfx_arg();
    icashfx_config_default();
    icashfx_config_set(key, value);
    return refused_op(ICASH_OP_COMPLETED, &arg);
}

static bool built_with(const char *key, const char *value) {
    club_request_t request;
    icash_arg_t arg = icashfx_arg();
    icashfx_config_default();
    icashfx_config_set(key, value);
    icashfx_session_open(&g_session);
    return icashfx_build(&g_session, ICASH_OP_COMPLETED, &arg, &request);
}

static void t_null_arguments_are_refused(ctest_t *t) {
    club_config_t config = icashfx_config();
    club_slices_t slices = icashfx_slices();
    icash_arg_t arg = icashfx_arg();
    club_net_wanted_t wanted = icashfx_wanted(ICASH_OP_ITEMS, &arg);
    char storage[64];
    core_buf_t scratch;
    club_request_t request;
    icashfx_session_open(&g_session);
    CHECK(t, core_buf_init(&scratch, storage, sizeof storage));
    CHECK(t, !icash_build(NULL, &config, &slices, &wanted, &scratch, &request));
    CHECK(t, !icash_build(&g_session, NULL, &slices, &wanted, &scratch, &request));
    CHECK(t, !icash_build(&g_session, &config, NULL, &wanted, &scratch, &request));
    CHECK(t, !icash_build(&g_session, &config, &slices, NULL, &scratch, &request));
    CHECK(t, !icash_build(&g_session, &config, &slices, &wanted, NULL, &request));
    CHECK(t, !icash_build(&g_session, &config, &slices, &wanted, &scratch, NULL));
}

static void t_another_adapter_an_unknown_op_and_no_time_are_refused(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    club_net_wanted_t wanted = icashfx_wanted(ICASH_OP_ITEMS, &arg);
    icashfx_session_open(&g_session);
    wanted.adapter = CLUB_ADAPTER_D1;
    CHECK(t, refused_unchanged(&g_session, &wanted, ICASHFX_SCRATCH_BYTES));
    CHECK(t, refused_op(0, &arg));
    CHECK(t, refused_op(11, &arg));
    arg.now_utc = 0;
    CHECK(t, refused_op(ICASH_OP_ITEMS, &arg));
    arg.now_utc = -1;
    CHECK(t, refused_op(ICASH_OP_RECEIPT, &arg));
}

static void t_each_missing_required_key_is_refused(ctest_t *t) {
    static const char *const keys[] = {"ICASH_KEY", "ICASH_SECRET", "ICASH_USER", "ICASH_WAREHOUSE",
                                       "ICASH_DOOR_REGISTERS", "ICASH_BAR_REGISTERS", "ICASH_CASH_PAY_TYPES",
                                       "ICASH_CARD_PAY_TYPES", "ICASH_TIP_ITEMS"};
    size_t index;
    for (index = 0; index < sizeof keys / sizeof keys[0]; index++) CHECK(t, refused_with(keys[index], NULL));
    CHECK(t, built_with("ICASH_RECEIPTS_FROM", NULL));
}

static char g_long_a[200];
static char g_long_b[200];

static const char *repeated(char *buf, char letter, size_t count) {
    memset(buf, 0, 200);
    memset(buf, letter, count);
    return buf;
}

static void t_invalid_credentials_are_refused(ctest_t *t) {
    CHECK(t, refused_with("ICASH_KEY", "k3y with space"));
    CHECK(t, refused_with("ICASH_KEY", "k\x7f"));
    CHECK(t, refused_with("ICASH_KEY", repeated(g_long_a, 'k', ICASH_KEY_MAX_BYTES + 1)));
    CHECK(t, built_with("ICASH_KEY", repeated(g_long_b, 'k', ICASH_KEY_MAX_BYTES)));
    CHECK(t, refused_with("ICASH_SECRET", repeated(g_long_a, 's', ICASH_SECRET_MAX_BYTES + 1)));
    CHECK(t, built_with("ICASH_SECRET", repeated(g_long_b, 's', ICASH_SECRET_MAX_BYTES)));
    CHECK(t, built_with("ICASH_SECRET", "s p a letter e"));
    CHECK(t, refused_with("ICASH_USER", "0"));
    CHECK(t, refused_with("ICASH_USER", "027"));
    CHECK(t, refused_with("ICASH_USER", "4294967296"));
    CHECK(t, refused_with("ICASH_USER", "27a"));
    CHECK(t, built_with("ICASH_USER", "4294967295"));
    CHECK(t, refused_with("ICASH_WAREHOUSE", "-4711"));
    CHECK(t, refused_with("ICASH_WAREHOUSE", "12345678901"));
}

static void t_invalid_register_and_pay_type_lists_are_refused(ctest_t *t) {
    CHECK(t, refused_with("ICASH_DOOR_REGISTERS", "1,1"));
    CHECK(t, refused_with("ICASH_DOOR_REGISTERS", "1, 5"));
    CHECK(t, refused_with("ICASH_DOOR_REGISTERS", "1,"));
    CHECK(t, refused_with("ICASH_DOOR_REGISTERS", "0"));
    CHECK(t, refused_with("ICASH_DOOR_REGISTERS", "1,2,3,6,7,8,9,10,11"));
    CHECK(t, built_with("ICASH_DOOR_REGISTERS", "1,2,3,6,7,8,9,10"));
    CHECK(t, refused_with("ICASH_BAR_REGISTERS", "4,5"));
    CHECK(t, refused_with("ICASH_CASH_PAY_TYPES", "x"));
    CHECK(t, refused_with("ICASH_CARD_PAY_TYPES", "3,1"));
}

static void t_invalid_tip_items_and_start_day_are_refused(ctest_t *t) {
    CHECK(t, refused_with("ICASH_TIP_ITEMS", "TIP 1"));
    CHECK(t, refused_with("ICASH_TIP_ITEMS", "A,B,C,D,E"));
    CHECK(t, refused_with("ICASH_TIP_ITEMS", "TIP-1,"));
    CHECK(t, refused_with("ICASH_TIP_ITEMS", "TTTTTTTTTTTTTTTTTTTTT"));
    CHECK(t, built_with("ICASH_TIP_ITEMS", "TTTTTTTTTTTTTTTTTTTT,A,B,C"));
    CHECK(t, refused_with("ICASH_RECEIPTS_FROM", "2025-13-01"));
    CHECK(t, refused_with("ICASH_RECEIPTS_FROM", "2025-11-1"));
}

static void t_map_load_fills_the_mapping_or_nothing(ctest_t *t) {
    club_config_t config;
    icash_map_t map;
    icashfx_config_default();
    config = icashfx_config();
    CHECK(t, icash_map_load(&config, &map));
    CHECK_EQ_U64(t, map.n_bar, 1);
    CHECK_EQ_U64(t, map.bar[0], 4);
    CHECK_EQ_U64(t, map.n_card, 2);
    CHECK_EQ_U64(t, map.card[1], 7);
    CHECK_EQ_U64(t, map.tip_len[0], 5);
    icashfx_config_set("ICASH_TIP_ITEMS", NULL);
    memset(&map, 0x3C, sizeof map);
    CHECK(t, !icash_map_load(&config, &map));
    CHECK_EQ_U64(t, map.n_bar, 0x3C);
    CHECK(t, !icash_map_load(NULL, &map));
    CHECK(t, !icash_map_load(&config, NULL));
}

static void t_a_push_without_a_catalog_or_a_waiting_change_is_refused(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    arg.id = 1;
    arg.rev = 1;
    CHECK(t, refused_op(ICASH_OP_ADD, &arg));
    icashfx_catalog_open();
    CHECK(t, refused_op(ICASH_OP_ADD, &arg));
    arg.id = icashfx_request_add("Мохито", 650);
    icashfx_change_refused(arg.id, 1);
    CHECK(t, refused_op(ICASH_OP_ADD, &arg));
}

static void t_a_stale_rev_or_the_wrong_kind_is_refused(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    pos_request_change_t change;
    icashfx_catalog_open();
    arg.id = icashfx_request_add("Мохито", 650);
    arg.rev = 2;
    CHECK(t, refused_op(ICASH_OP_ADD, &arg));
    arg.rev = 1;
    CHECK(t, refused_op(ICASH_OP_UPDATE, &arg));
    memset(&change, 0, sizeof change);
    change.key = icashfx_key_of(52);
    change.mask = POS_FIELD_PRICE;
    change.price_cents = 280;
    arg.id = icashfx_request_change(&change);
    CHECK(t, arg.id != 0);
    CHECK(t, refused_op(ICASH_OP_ADD, &arg));
}

static void t_a_request_that_does_not_fit_the_scratch_is_refused(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    club_net_wanted_t wanted = icashfx_wanted(ICASH_OP_COMPLETED, &arg);
    club_request_t request;
    icashfx_session_open(&g_session);
    CHECK(t, refused_unchanged(&g_session, &wanted, 40));
    CHECK(t, refused_unchanged(&g_session, &wanted, 382));
    CHECK(t, icashfx_build_in(&g_session, &wanted, 383, &request));
    CHECK_EQ_U64(t, request.body.len, 305);
}

CTEST_SUITE("icashwire_refuse", {"null_arguments_are_refused", t_null_arguments_are_refused},
            {"another_adapter_an_unknown_op_and_no_time_are_refused",
             t_another_adapter_an_unknown_op_and_no_time_are_refused},
            {"each_missing_required_key_is_refused", t_each_missing_required_key_is_refused},
            {"invalid_credentials_are_refused", t_invalid_credentials_are_refused},
            {"invalid_register_and_pay_type_lists_are_refused", t_invalid_register_and_pay_type_lists_are_refused},
            {"invalid_tip_items_and_start_day_are_refused", t_invalid_tip_items_and_start_day_are_refused},
            {"map_load_fills_the_mapping_or_nothing", t_map_load_fills_the_mapping_or_nothing},
            {"a_push_without_a_catalog_or_a_waiting_change_is_refused",
             t_a_push_without_a_catalog_or_a_waiting_change_is_refused},
            {"a_stale_rev_or_the_wrong_kind_is_refused", t_a_stale_rev_or_the_wrong_kind_is_refused},
            {"a_request_that_does_not_fit_the_scratch_is_refused", t_a_request_that_does_not_fit_the_scratch_is_refused})
