#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

static viva_config_set full_config(void) {
    viva_config_set config;
    memset(&config, 0, sizeof config);
    for (uint32_t index = 0; index < 16; index++) config.terminals[index] = 16000001u + index;
    config.terminals[15] = UINT32_MAX;
    config.start_day = 20785;
    config.terminal_count = 16;
    config.start_set = 1;
    return config;
}

static const viva_parse_config *config_now(void) {
    return evtest_state(&viva_parse_bench_kit()->bench, "viva.config", NULL);
}

static void t_a_config_set_becomes_the_config_selector(ctest_t *test) {
    viva_config_set config = full_config();
    const viva_parse_config *held;
    CHECK(test, viva_parse_bench_open());
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_CONFIG_SET, &config, sizeof config, true), EVTEST_OK);
    held = config_now();
    CHECK(test, held != NULL);
    if (held == NULL) return;
    CHECK_EQ_U64(test, held->terminals[0], 16000001);
    CHECK_EQ_U64(test, held->terminals[14], 16000015);
    CHECK_EQ_U64(test, held->terminals[15], 4294967295u);
    CHECK_EQ_I64(test, held->start_day, 20785);
    CHECK_EQ_U64(test, held->terminal_count, 16);
    CHECK_EQ_U64(test, held->start_set, 1);
    CHECK_EQ_U64(test, held->reserved[0] | held->reserved[1], 0);
}

static void t_a_later_config_set_replaces_the_whole_config(ctest_t *test) {
    viva_config_set config = full_config();
    viva_config_set empty;
    viva_parse_config zero;
    memset(&empty, 0, sizeof empty);
    memset(&zero, 0, sizeof zero);
    CHECK(test, viva_parse_bench_open());
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_CONFIG_SET, &config, sizeof config, true), EVTEST_OK);
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_CONFIG_SET, &empty, sizeof empty, true), EVTEST_OK);
    CHECK(test, config_now() != NULL && memcmp(config_now(), &zero, sizeof zero) == 0);
}

static void t_a_refold_of_the_log_gives_the_same_config(ctest_t *test) {
    viva_config_set config = full_config();
    viva_parse_config folded;
    viva_parse_config expected;
    CHECK(test, viva_parse_bench_open());
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_CONFIG_SET, &config, sizeof config, true), EVTEST_OK);
    CHECK(test, config_now() != NULL);
    if (config_now() == NULL) return;
    folded = *config_now();
    CHECK_EQ_I64(test, evtest_kit_refold(viva_parse_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(config_now(), &folded, sizeof folded) == 0);
    viva_parse_config_from(&config, &expected);
    CHECK(test, memcmp(&expected, &folded, sizeof folded) == 0);
}

static void t_stored_counts_past_the_limits_are_kept_as_stored(ctest_t *test) {
    viva_config_set config = full_config();
    config.terminal_count = 255;
    config.start_set = 255;
    config.start_day = INT32_MIN;
    CHECK(test, viva_parse_bench_open());
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_CONFIG_SET, &config, sizeof config, true), EVTEST_OK);
    CHECK(test, config_now() != NULL);
    if (config_now() == NULL) return;
    CHECK_EQ_U64(test, config_now()->terminal_count, 255);
    CHECK_EQ_U64(test, config_now()->start_set, 255);
    CHECK_EQ_I64(test, config_now()->start_day, INT32_MIN);
}

CTEST_SUITE("viva_parse_config",
            {"a_config_set_becomes_the_config_selector", t_a_config_set_becomes_the_config_selector},
            {"a_later_config_set_replaces_the_whole_config", t_a_later_config_set_replaces_the_whole_config},
            {"a_refold_of_the_log_gives_the_same_config", t_a_refold_of_the_log_gives_the_same_config},
            {"stored_counts_past_the_limits_are_kept_as_stored", t_stored_counts_past_the_limits_are_kept_as_stored})
