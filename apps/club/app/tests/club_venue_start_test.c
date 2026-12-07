#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"

static const char venue[] =
    "ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=4\nICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=3,7\n"
    "ICASH_TIP_ITEMS=TIP-1,9001\nVIVA_TILL_TERMINALS=16000001,16000002\nVIVA_SALES_FROM=2025-01-01\n"
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_BRAND_4=6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 https://cafe.example/program Example Cafe\n";

static const char changed[] =
    "ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=4,6\nICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=3,7\n"
    "ICASH_TIP_ITEMS=TIP-1,9001\nVIVA_TILL_TERMINALS=16000001,16000002\nVIVA_SALES_FROM=2025-01-01\n"
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_BRAND_4=6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 https://cafe.example/program Example Cafe\n";

static const char refused[] = "ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=5\nICASH_CASH_PAY_TYPES=1\n"
                              "ICASH_CARD_PAY_TYPES=3\nICASH_TIP_ITEMS=T\n";

static char file_text[2048];

static bool write_file(const char *keys) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(file_text, sizeof file_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\nACCESS_MODE=enforce\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr, keys);
    if (written <= 0 || (size_t)written >= sizeof file_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), file_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool first_start(const char *keys) {
    hostsim_config given = {.root = club_sim_root(0)};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || !write_file(keys)) return false;
    return hostsim_serve_keys(&club_sim_host) == 1 && club_sim_again();
}

static bool restart(const char *keys) { return club_sim_stopped() && write_file(keys) && club_sim_again(); }

static uint32_t posted(uint16_t kind) {
    if (!club_sim_walk(&club_sim_walked)) return UINT32_MAX;
    return walk_kit_kinds(&club_sim_walked, CLUB_OUTSIDE, kind);
}

static bool posted_are(uint32_t tills, uint32_t config, uint32_t brands) {
    return posted(ICASH_TILLS_SET) == tills && posted(VIVA_CONFIG_SET) == config && posted(D1_BRANDS_SET) == brands;
}

static const void *state_of(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_OUTSIDE, name, &found);
    return found == bytes ? state : NULL;
}

static void dump(void) {
    for (uint32_t index = 0; index < hostsim_line_count(&club_sim_host); index++) fprintf(stderr, "LINE %s\n", hostsim_line_at(&club_sim_host, index)->text);
}

static void t_a_start_posts_each_configured_setting_once(ctest_t *test) {
    if (!first_start(venue)) dump();
    const icash_parse_receipts_tills *tills;
    const viva_parse_config *config;
    const d1_parse_brands *brands;
    CHECK(test, first_start(venue));
    tills = state_of("icash.tills", sizeof *tills);
    config = state_of("viva.config", sizeof *config);
    brands = state_of("d1.brands", sizeof *brands);
    CHECK(test, tills != NULL && config != NULL && brands != NULL);
    if (tills == NULL || config == NULL || brands == NULL) return;
    CHECK_EQ_U64(test, tills->door_count, 2);
    CHECK_EQ_U64(test, tills->card[1], 7);
    CHECK_EQ_U64(test, tills->tip_count, 2);
    CHECK_EQ_U64(test, config->terminal_count, 2);
    CHECK_EQ_I64(test, config->start_day, 20089);
    CHECK_EQ_U64(test, brands->count, 2);
    CHECK_EQ_U64(test, brands->brand[1].brand, 4);
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(1, 1, 1));
}

static void t_the_log_of_a_configured_start_replays_the_same(ctest_t *test) {
    evreplay_report report = {0};
    CHECK(test, first_start(venue));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

static void t_the_same_file_twice_posts_nothing(ctest_t *test) {
    CHECK(test, first_start(venue));
    CHECK(test, restart(venue));
    CHECK(test, restart(venue));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(1, 1, 1));
}

static void t_a_changed_value_posts_once(ctest_t *test) {
    const icash_parse_receipts_tills *tills;
    CHECK(test, first_start(venue));
    CHECK(test, restart(changed));
    tills = state_of("icash.tills", sizeof *tills);
    CHECK(test, tills != NULL && tills->bar_count == 2 && tills->bar[1] == 6);
    CHECK(test, restart(changed));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(2, 1, 1));
}

static void t_removed_keys_post_the_unconfigured_value_once(ctest_t *test) {
    static const d1_parse_brands none;
    const d1_parse_brands *brands;
    CHECK(test, first_start(venue));
    CHECK(test, restart(""));
    brands = state_of("d1.brands", sizeof *brands);
    CHECK(test, brands != NULL && memcmp(brands, &none, sizeof none) == 0);
    CHECK(test, restart(""));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(2, 2, 2));
}

static void t_a_file_without_venue_keys_posts_nothing(ctest_t *test) {
    CHECK(test, first_start(""));
    CHECK(test, restart(""));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(0, 0, 0));
}

static void t_an_invalid_value_stops_the_start_and_leaves_the_log(ctest_t *test) {
    uint32_t records;
    CHECK(test, first_start(venue));
    CHECK(test, club_sim_stopped());
    CHECK(test, club_sim_walk(&club_sim_walked));
    records = club_sim_walked.count;
    CHECK(test, write_file(refused));
    CHECK_EQ_I64(test, hostsim_start(&club_sim_host), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&club_sim_host,
                             "clubd: the configuration value is invalid: ICASH_BAR_REGISTERS shares an id with "
                             "ICASH_DOOR_REGISTERS") == 1);
    CHECK(test, club_sim_walk(&club_sim_walked));
    CHECK_EQ_U64(test, club_sim_walked.count, records);
}

CTEST_SUITE("club_venue_start",
            {"a_start_posts_each_configured_setting_once", t_a_start_posts_each_configured_setting_once},
            {"the_log_of_a_configured_start_replays_the_same", t_the_log_of_a_configured_start_replays_the_same},
            {"the_same_file_twice_posts_nothing", t_the_same_file_twice_posts_nothing},
            {"a_changed_value_posts_once", t_a_changed_value_posts_once},
            {"removed_keys_post_the_unconfigured_value_once", t_removed_keys_post_the_unconfigured_value_once},
            {"a_file_without_venue_keys_posts_nothing", t_a_file_without_venue_keys_posts_nothing},
            {"an_invalid_value_stops_the_start_and_leaves_the_log",
             t_an_invalid_value_stops_the_start_and_leaves_the_log})
