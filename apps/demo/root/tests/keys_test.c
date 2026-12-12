#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/drv/https/https.h"

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";
static const char SHOW[] = "\"counter\":64";
static const char SHOWN[] = "Counter 64 is 0.\n";
static const char NO_KEYS_TEXT[] = "Refused: the server cannot check sign-ins right now. Try again in a minute.";

static bool fetched_once(void) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = {KEYS_PATH, sizeof KEYS_PATH - 1u},
                             .body = hostsim_jwks(), .status = 200, .outcome = HTTPS_ANSWERED, .exchanged = 1,
                             .times = 1};
    if (!kit_bare(&demo_root_config) || hostsim_rule_add(&kit_sim, &answer) != 1) return false;
    return hostsim_start(&kit_sim) == HOSTSIM_RUNNING && kit_quiet() && kit_keys() != NULL &&
           kit_keys()->age_known == 1;
}

enum { SETTLE_TURNS = 64 };

static bool shown_now(const char *text) {
    uint32_t client = kit_tool(hostsim_now(&kit_sim), "show", SHOW);
    for (uint32_t turn = 0; turn < SETTLE_TURNS && !hostsim_settled(&kit_sim, client); turn++) {
        if (hostsim_turn(&kit_sim) != HOSTSIM_RUNNING) return false;
    }
    return kit_tool_answered(client, "show", SHOW, text);
}

static bool age_reaches(uint32_t age) {
    uint32_t before = kit_keys()->age_s;
    if (before + 3u < age) hostsim_advance(&kit_sim, (uint64_t)(age - before - 3u) * 1000u);
    for (uint32_t turn = 0; turn < SETTLE_TURNS && kit_keys()->age_s < age; turn++) {
        if (hostsim_turn(&kit_sim) != HOSTSIM_RUNNING) return false;
    }
    return kit_keys()->age_s == age;
}

static bool a_second_before(uint32_t limit) {
    uint32_t age = kit_keys()->age_s;
    if (age + 1u >= limit) return false;
    hostsim_advance(&kit_sim, (uint64_t)(limit - 1u - age) * 1000u);
    return kit_keys()->age_s < limit;
}

static void refused_from_a_day_on(ctest_t *test) {
    CHECK(test, shown_now(SHOWN));
    CHECK(test, a_second_before(KIT_DAY_S));
    CHECK(test, shown_now(SHOWN));
    CHECK(test, kit_keys()->age_s == KIT_DAY_S || age_reaches(KIT_DAY_S));
    CHECK_EQ_U64(test, kit_keys()->age_s, KIT_DAY_S);
    CHECK(test, shown_now(NO_KEYS_TEXT));
    CHECK_EQ_U64(test, hostsim_rule_used(&kit_sim, 1), 1);
    CHECK(test, hostsim_unmatched(&kit_sim) > 0);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

static void t_tokens_are_refused_when_the_keys_are_a_day_old(ctest_t *test) {
    CHECK(test, fetched_once());
    refused_from_a_day_on(test);
}

static void t_a_wall_clock_set_back_keeps_no_old_key_trusted(ctest_t *test) {
    CHECK(test, fetched_once());
    hostsim_wall_set(&kit_sim, HOSTSIM_WALL_START - KIT_DAY_S);
    refused_from_a_day_on(test);
}

CTEST_SUITE("keys", {"tokens_are_refused_when_the_keys_are_a_day_old", t_tokens_are_refused_when_the_keys_are_a_day_old},
            {"a_wall_clock_set_back_keeps_no_old_key_trusted", t_a_wall_clock_set_back_keeps_no_old_key_trusted})
