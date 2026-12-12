#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

enum { TILLS_ROW, CONFIG_ROW, BRANDS_ROW, HOLD_ROW, ACCOUNT_ROW };

static const char venue_file[] =
    "ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=4\nICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=3,7\n"
    "ICASH_TIP_ITEMS=TIP-1\nVIVA_TILL_TERMINALS=16000001\nVIVA_SALES_FROM=2025-01-01\n"
    "D1_BRAND_3=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n";

enum { DISK_FILES = 4, DISK_DATA = 4 * CREDFILE_BYTES, WHY_BYTES = 1024 };

static secrets store;
static simfs_t disk;
static _Alignas(16) unsigned char disk_memory[DISK_FILES * 1024 + DISK_DATA];
static char why_memory[WHY_BYTES];
static _Alignas(8) unsigned char payload[ROOT_SETTING_BYTES];

static secrets_rc kit_load(const char *text) {
    core_buf_t why;
    ports_kfs_t files;
    if (!simfs_init(&disk, disk_memory, sizeof disk_memory, DISK_FILES, DISK_DATA)) return SECRETS_E_ARG;
    files = simfs_port(&disk);
    if (files.ops->replace(files.ctx, core_str_from_cstr("credentials"), text, strlen(text), 0600) != PORTS_KFS_OK) {
        return SECRETS_E_ARG;
    }
    if (!core_buf_init(&why, why_memory, sizeof why_memory)) return SECRETS_E_ARG;
    return secrets_load(&store, files, core_str_from_cstr("credentials"), &why);
}
static char problem[64];

static root_setting_job job_of(const void *state) {
    memset(payload, 0, sizeof payload);
    memset(problem, 0, sizeof problem);
    return (root_setting_job){.store = &store, .state = state, .payload = payload, .problem = problem,
                              .capacity = sizeof payload, .problem_bytes = sizeof problem};
}

static uint8_t run(uint8_t row, const void *state, uint32_t *length) {
    root_setting_job job = job_of(state);
    uint8_t verdict = club_settings[row].make(&job);
    *length = job.length;
    return verdict;
}

static void t_the_venue_rows_name_outside_selectors_and_kinds(ctest_t *test) {
    CHECK_EQ_STR(test, club_settings[TILLS_ROW].selector, "icash.tills");
    CHECK_EQ_STR(test, club_settings[CONFIG_ROW].selector, "viva.config");
    CHECK_EQ_STR(test, club_settings[BRANDS_ROW].selector, "d1.brands");
    CHECK_EQ_U64(test, club_settings[TILLS_ROW].kind, 4114);
    CHECK_EQ_U64(test, club_settings[CONFIG_ROW].kind, 12304);
    CHECK_EQ_U64(test, club_settings[BRANDS_ROW].kind, 8207);
    CHECK_EQ_U64(test, club_settings[TILLS_ROW].state_bytes, 224);
    CHECK_EQ_U64(test, club_settings[CONFIG_ROW].state_bytes, 72);
    CHECK_EQ_U64(test, club_settings[BRANDS_ROW].state_bytes, 776);
    for (size_t row = TILLS_ROW; row <= BRANDS_ROW; row++) CHECK_EQ_U64(test, club_settings[row].system, 2);
}

static void t_the_hold_row_posts_one_slot_to_front_until_the_pace_holds_it(ctest_t *test) {
    static signin_pace pace;
    signin_hold hold;
    uint32_t length = 0;
    CHECK_EQ_STR(test, club_settings[HOLD_ROW].selector, "signin.pace");
    CHECK_EQ_U64(test, club_settings[HOLD_ROW].system, 3);
    CHECK_EQ_U64(test, club_settings[HOLD_ROW].kind, 4143);
    CHECK_EQ_U64(test, club_settings[HOLD_ROW].state_bytes, sizeof pace);
    CHECK_EQ_U64(test, run(HOLD_ROW, NULL, &length), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, length, sizeof hold);
    memcpy(&hold, payload, sizeof hold);
    CHECK_EQ_U64(test, hold.slots, 1);
    CHECK_EQ_U64(test, run(HOLD_ROW, &pace, &length), ROOT_SETTING_POST);
    pace.hold_slots = 1;
    CHECK_EQ_U64(test, run(HOLD_ROW, &pace, &length), ROOT_SETTING_SAME);
}

static void t_without_a_state_each_row_posts_its_event(ctest_t *test) {
    uint32_t length = 0;
    icash_tills_set tills;
    d1_brands_set fixed;
    CHECK_EQ_U64(test, kit_load(venue_file), SECRETS_OK);
    CHECK_EQ_U64(test, run(TILLS_ROW, NULL, &length), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, length, 224);
    memcpy(&tills, payload, sizeof tills);
    CHECK_EQ_U64(test, tills.card[1], 7);
    CHECK_EQ_U64(test, run(CONFIG_ROW, NULL, &length), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, length, 72);
    CHECK_EQ_U64(test, run(BRANDS_ROW, NULL, &length), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, length, 8 + 96);
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.count, 1);
    CHECK_EQ_U64(test, payload[8 + 16], 3);
}

static void t_a_state_equal_to_the_file_posts_nothing(ctest_t *test) {
    static icash_parse_receipts_tills tills;
    static viva_parse_config config;
    static d1_parse_brands brands;
    uint32_t length = 0;
    CHECK_EQ_U64(test, kit_load(venue_file), SECRETS_OK);
    CHECK_EQ_U64(test, run(TILLS_ROW, NULL, &length), ROOT_SETTING_POST);
    icash_parse_receipts_tills_from((const icash_tills_set *)(const void *)payload, &tills);
    CHECK_EQ_U64(test, run(TILLS_ROW, &tills, &length), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, run(CONFIG_ROW, NULL, &length), ROOT_SETTING_POST);
    viva_parse_config_from((const viva_config_set *)(const void *)payload, &config);
    CHECK_EQ_U64(test, run(CONFIG_ROW, &config, &length), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, run(BRANDS_ROW, NULL, &length), ROOT_SETTING_POST);
    d1_parse_brands_from((const d1_brands_set *)(const void *)payload, (ev_bytes){.bytes = payload + 8, .len = length - 8}, &brands);
    CHECK_EQ_U64(test, run(BRANDS_ROW, &brands, &length), ROOT_SETTING_SAME);
    brands.brand[0].name[0] = 'e';
    CHECK_EQ_U64(test, run(BRANDS_ROW, &brands, &length), ROOT_SETTING_POST);
    config.terminals[0]++;
    CHECK_EQ_U64(test, run(CONFIG_ROW, &config, &length), ROOT_SETTING_POST);
    tills.tip_count = 0;
    CHECK_EQ_U64(test, run(TILLS_ROW, &tills, &length), ROOT_SETTING_POST);
}

static void t_a_file_without_venue_keys_matches_a_zero_state(ctest_t *test) {
    static icash_parse_receipts_tills tills;
    static viva_parse_config config;
    static d1_parse_brands brands;
    uint32_t length = 0;
    CHECK_EQ_U64(test, kit_load("ACCESS_MODE=enforce\n"), SECRETS_OK);
    CHECK_EQ_U64(test, run(TILLS_ROW, &tills, &length), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, run(CONFIG_ROW, &config, &length), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, run(BRANDS_ROW, &brands, &length), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, length, 8);
    config.start_set = 1;
    CHECK_EQ_U64(test, run(CONFIG_ROW, &config, &length), ROOT_SETTING_POST);
}

static void t_a_refusal_names_the_key_and_the_rule_but_not_the_value(ctest_t *test) {
    uint32_t length = 0;
    CHECK_EQ_U64(test, kit_load("ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=5\nICASH_CASH_PAY_TYPES=1\n"
                                "ICASH_CARD_PAY_TYPES=3\nICASH_TIP_ITEMS=T\nVIVA_SALES_FROM=2025-02-30\n"
                                "D1_BRAND_8=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 12345678901234567890123456789012345678901 n\n"),
                  SECRETS_OK);
    CHECK_EQ_U64(test, run(TILLS_ROW, NULL, &length), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "ICASH_BAR_REGISTERS shares an id with ICASH_DOOR_REGISTERS");
    CHECK_EQ_U64(test, run(CONFIG_ROW, NULL, &length), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "VIVA_SALES_FROM is not a day YYYY-MM-DD");
    CHECK_EQ_U64(test, run(BRANDS_ROW, NULL, &length), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "D1_BRAND_8 has an address that is not 1 to 40 printable bytes");
    CHECK(test, strstr(problem, "5c1d") == NULL);
}

static void t_a_long_problem_keeps_the_pieces_that_fit(ctest_t *test) {
    root_setting_job job = job_of(NULL);
    CHECK_EQ_U64(test, kit_load("VIVA_TILL_TERMINALS=0\n"), SECRETS_OK);
    job.problem_bytes = 21;
    CHECK_EQ_U64(test, club_settings[CONFIG_ROW].make(&job), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "VIVA_TILL_TERMINALS ");
    job = job_of(NULL);
    job.problem_bytes = 8;
    CHECK_EQ_U64(test, club_settings[CONFIG_ROW].make(&job), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "");
    job = job_of(NULL);
    job.problem = NULL;
    CHECK_EQ_U64(test, club_settings[CONFIG_ROW].make(&job), ROOT_SETTING_REFUSED);
    job = job_of(NULL);
    job.problem_bytes = 0;
    CHECK_EQ_U64(test, club_settings[CONFIG_ROW].make(&job), ROOT_SETTING_REFUSED);
    CHECK_EQ_U64(test, problem[0], 0);
}

static void t_a_payload_room_too_small_is_a_refusal(ctest_t *test) {
    root_setting_job job = job_of(NULL);
    CHECK_EQ_U64(test, kit_load(venue_file), SECRETS_OK);
    job.capacity = 223;
    CHECK_EQ_U64(test, club_settings[TILLS_ROW].make(&job), ROOT_SETTING_REFUSED);
    job = job_of(NULL);
    job.capacity = 224;
    CHECK_EQ_U64(test, club_settings[TILLS_ROW].make(&job), ROOT_SETTING_POST);
    job = job_of(NULL);
    job.payload = NULL;
    CHECK_EQ_U64(test, club_settings[CONFIG_ROW].make(&job), ROOT_SETTING_REFUSED);
}

static void t_the_names_of_unknown_keys_and_rules_are_safe(ctest_t *test) {
    CHECK_EQ_STR(test, club_venue_key_name(15), "an unknown key");
    CHECK_EQ_STR(test, club_venue_rule_text(14), "breaks an unknown rule");
    CHECK_EQ_STR(test, club_venue_key_name(14), "D1_BRAND_8");
    CHECK_EQ_STR(test, club_venue_rule_text(13), "repeats the outside id of an earlier brand");
    CHECK_EQ_STR(test, club_venue_key_name(0), "ICASH_DOOR_REGISTERS");
    CHECK_EQ_STR(test, club_venue_key_name(5), "VIVA_TILL_TERMINALS");
    CHECK_EQ_STR(test, club_venue_key_name(6), "VIVA_SALES_FROM");
    CHECK_EQ_STR(test, club_venue_key_name(7), "D1_BRAND_1");
    CHECK_EQ_STR(test, club_venue_rule_text(0), "is valid");
}

static void t_the_key_and_rule_numbers_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, VENUE_KEY_DOOR, 0);
    CHECK_EQ_U64(test, VENUE_KEY_BAR, 1);
    CHECK_EQ_U64(test, VENUE_KEY_CASH, 2);
    CHECK_EQ_U64(test, VENUE_KEY_CARD, 3);
    CHECK_EQ_U64(test, VENUE_KEY_TIPS, 4);
    CHECK_EQ_U64(test, VENUE_KEY_TERMINALS, 5);
    CHECK_EQ_U64(test, VENUE_KEY_SALES_FROM, 6);
    CHECK_EQ_U64(test, VENUE_KEY_BRAND_FIRST, 7);
    CHECK_EQ_U64(test, VENUE_KEYS, 15);
    CHECK_EQ_U64(test, VENUE_OK, 0);
    CHECK_EQ_U64(test, VENUE_NOT_IDS, 1);
    CHECK_EQ_U64(test, VENUE_TOO_MANY, 2);
    CHECK_EQ_U64(test, VENUE_REPEATED, 3);
    CHECK_EQ_U64(test, VENUE_SHARES_DOOR, 4);
    CHECK_EQ_U64(test, VENUE_SHARES_CASH, 5);
    CHECK_EQ_U64(test, VENUE_NOT_TIPS, 6);
    CHECK_EQ_U64(test, VENUE_PARTIAL, 7);
    CHECK_EQ_U64(test, VENUE_NOT_A_DAY, 8);
    CHECK_EQ_U64(test, VENUE_NOT_A_BRAND, 9);
    CHECK_EQ_U64(test, VENUE_NOT_AN_OUTSIDE_ID, 10);
    CHECK_EQ_U64(test, VENUE_NOT_AN_ADDRESS, 11);
    CHECK_EQ_U64(test, VENUE_NOT_A_NAME, 12);
    CHECK_EQ_U64(test, VENUE_SAME_BRAND, 13);
    CHECK_EQ_U64(test, VENUE_RULES, 14);
    CHECK_EQ_U64(test, CLUB_SETTINGS, 4);
    CHECK_EQ_U64(test, CLUB_HOLD_SLOTS, 1);
    CHECK_EQ_U64(test, CLUB_VENUE_ICASH_KEYS, 5);
    CHECK_EQ_U64(test, CLUB_VENUE_BRAND_KEYS, 8);
}

static const char account_keys[] =
    "VIVA_ACCOUNT_CLIENT_ID=invented-client\nVIVA_ACCOUNT_CLIENT_ID_HOSTS=accounts.vivapayments.com\n"
    "VIVA_ACCOUNT_CLIENT_SECRET=invented-secret\nVIVA_ACCOUNT_CLIENT_SECRET_HOSTS=accounts.vivapayments.com\n";

static const char client_only[] =
    "VIVA_ACCOUNT_CLIENT_ID=invented-client\nVIVA_ACCOUNT_CLIENT_ID_HOSTS=accounts.vivapayments.com\n";

static const char keys_for_another_host[] =
    "VIVA_ACCOUNT_CLIENT_ID=invented-client\nVIVA_ACCOUNT_CLIENT_ID_HOSTS=www.vivapayments.com\n"
    "VIVA_ACCOUNT_CLIENT_SECRET=invented-secret\nVIVA_ACCOUNT_CLIENT_SECRET_HOSTS=www.vivapayments.com\n";

static int account_posted(const char *text, const viva_sync_sync *state) {
    viva_account_set account;
    uint32_t length = 0;
    uint8_t verdict;
    if (kit_load(text) != SECRETS_OK) return -1;
    verdict = run(ACCOUNT_ROW, state, &length);
    if (verdict == ROOT_SETTING_SAME) return 2;
    if (verdict != ROOT_SETTING_POST || length != sizeof account) return -1;
    memcpy(&account, payload, sizeof account);
    return account.keys;
}

static void t_the_account_row_posts_to_viva_sync(ctest_t *test) {
    CHECK_EQ_STR(test, club_settings[ACCOUNT_ROW].selector, "viva.sync");
    CHECK_EQ_U64(test, club_settings[ACCOUNT_ROW].system, 2);
    CHECK_EQ_U64(test, club_settings[ACCOUNT_ROW].kind, 12305);
    CHECK_EQ_U64(test, club_settings[ACCOUNT_ROW].state_bytes, sizeof(viva_sync_sync));
}

static void t_the_account_keys_are_on_only_when_both_reach_accounts(ctest_t *test) {
    static viva_sync_sync off;
    static viva_sync_sync given;
    given.account_keys = 1;
    CHECK_EQ_I64(test, account_posted(venue_file, NULL), 0);
    CHECK_EQ_I64(test, account_posted(venue_file, &off), 2);
    CHECK_EQ_I64(test, account_posted(venue_file, &given), 0);
    CHECK_EQ_I64(test, account_posted(account_keys, NULL), 1);
    CHECK_EQ_I64(test, account_posted(account_keys, &off), 1);
    CHECK_EQ_I64(test, account_posted(account_keys, &given), 2);
    CHECK_EQ_I64(test, account_posted(client_only, &off), 2);
    CHECK_EQ_I64(test, account_posted(keys_for_another_host, &off), 2);
}

CTEST_SUITE("club_venue_settings",
            {"the_venue_rows_name_outside_selectors_and_kinds", t_the_venue_rows_name_outside_selectors_and_kinds},
            {"the_hold_row_posts_one_slot_to_front_until_the_pace_holds_it",
             t_the_hold_row_posts_one_slot_to_front_until_the_pace_holds_it},
            {"without_a_state_each_row_posts_its_event", t_without_a_state_each_row_posts_its_event},
            {"a_state_equal_to_the_file_posts_nothing", t_a_state_equal_to_the_file_posts_nothing},
            {"a_file_without_venue_keys_matches_a_zero_state", t_a_file_without_venue_keys_matches_a_zero_state},
            {"a_refusal_names_the_key_and_the_rule_but_not_the_value",
             t_a_refusal_names_the_key_and_the_rule_but_not_the_value},
            {"a_long_problem_keeps_the_pieces_that_fit", t_a_long_problem_keeps_the_pieces_that_fit},
            {"a_payload_room_too_small_is_a_refusal", t_a_payload_room_too_small_is_a_refusal},
            {"the_names_of_unknown_keys_and_rules_are_safe", t_the_names_of_unknown_keys_and_rules_are_safe},
            {"the_key_and_rule_numbers_are_fixed", t_the_key_and_rule_numbers_are_fixed},
            {"the_account_row_posts_to_viva_sync", t_the_account_row_posts_to_viva_sync},
            {"the_account_keys_are_on_only_when_both_reach_accounts",
             t_the_account_keys_are_on_only_when_both_reach_accounts})
