#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/need.h"

static evtest_kit kit;

static bool opens_with(evtest_need_config config) {
    return need_open_with(&kit, &config);
}

static void t_a_good_config_opens_and_hides_the_wakes(ctest_t *test) {
    CHECK(test, opens_with(need_config));
    CHECK(test, kit.bench.need.need != NULL);
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
}

static void t_a_config_without_a_function_is_refused(ctest_t *test) {
    evtest_need_config config = need_config;
    config.need = NULL;
    CHECK(test, !opens_with(config));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_ARG);
}

static void t_a_config_naming_no_state_is_refused(ctest_t *test) {
    evtest_need_config config = need_config;
    config.wake_selector = "need.missing";
    CHECK(test, !opens_with(config));
    config.wake_selector = NULL;
    CHECK(test, !opens_with(config));
}

static void t_a_config_with_the_wake_past_the_state_is_refused(ctest_t *test) {
    evtest_need_config config = need_config;
    config.wake_offset = sizeof(need_state) - 3;
    CHECK(test, !opens_with(config));
    config.wake_offset = UINT32_MAX;
    CHECK(test, !opens_with(config));
    config.wake_offset = sizeof(need_state) - sizeof(uint32_t);
    CHECK(test, opens_with(config));
}

static void t_a_config_with_unknown_or_equal_kinds_is_refused(ctest_t *test) {
    evtest_need_config config = need_config;
    config.tick_kind = NEED_WAKE;
    CHECK(test, !opens_with(config));
    config = need_config;
    config.tick_kind = EV_NO_KIND;
    CHECK(test, !opens_with(config));
    config = need_config;
    config.wake_kind = NEED_WAKE + 1;
    CHECK(test, !opens_with(config));
}

static void t_reopening_without_need_forgets_the_hook(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, need_open_plain(&kit));
    CHECK(test, kit.bench.need.need == NULL);
    need_mode = NEED_MODE_SET_AFTER_TWO;
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
}

static void t_the_kit_stays_within_its_size_bound(ctest_t *test) {
    CHECK(test, sizeof(evtest_kit) < 65536);
    CHECK(test, sizeof(evtest_kit) - sizeof(evtest) <= 128);
}

CTEST_SUITE("need_open",
            {"a_good_config_opens_and_hides_the_wakes", t_a_good_config_opens_and_hides_the_wakes},
            {"a_config_without_a_function_is_refused", t_a_config_without_a_function_is_refused},
            {"a_config_naming_no_state_is_refused", t_a_config_naming_no_state_is_refused},
            {"a_config_with_the_wake_past_the_state_is_refused", t_a_config_with_the_wake_past_the_state_is_refused},
            {"a_config_with_unknown_or_equal_kinds_is_refused", t_a_config_with_unknown_or_equal_kinds_is_refused},
            {"reopening_without_need_forgets_the_hook", t_reopening_without_need_forgets_the_hook},
            {"the_kit_stays_within_its_size_bound", t_the_kit_stays_within_its_size_bound})
