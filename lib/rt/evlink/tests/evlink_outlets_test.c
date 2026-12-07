#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

static kit_host g_host;

static void open_with(ctest_t *test, const ev_application *application) {
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, application)), EVLINK_OK);
}

static void t_prior_outlet_without_step_group_is_false(ctest_t *test) {
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_host.links), 0);
    CHECK(test, !evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_MARK));
    CHECK(test, !evlink_prior_outlet(&g_host.links, ALPHA, EV_KIND_STEP_REFUSED));
    CHECK(test, !evlink_prior_outlet(NULL, ALPHA, ALPHA_MARK));
}

static void t_prior_outlet_is_the_set_of_the_open_in_force_at_last_step_group(ctest_t *test) {
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    open_with(test, &pair_noted_application);
    CHECK(test, evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_MARK));
    CHECK(test, !evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_NOTE));
    CHECK(test, evlink_prior_outlet(&g_host.links, BETA, BETA_NOTE));
    CHECK(test, !evlink_prior_outlet(&g_host.links, BETA, BETA_TICK));
    CHECK(test, !evlink_prior_outlet(&g_host.links, GAMMA, ALPHA_MARK));
    CHECK(test, !evlink_prior_outlet(&g_host.links, EV_MAX_SYSTEMS, ALPHA_MARK));
}

static void t_prior_outlet_across_opens_without_step_group_between(ctest_t *test) {
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    open_with(test, &pair_noted_application);
    open_with(test, &pair_noted_application);
    open_with(test, &pair_noted_application);
    CHECK(test, evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_MARK));
    CHECK(test, !evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_NOTE));
    CHECK_EQ_U64(test, g_host.links.latest[ALPHA].kinds[0], ALPHA_NOTE);
}

static void t_prior_outlet_across_opens_with_step_group_between(ctest_t *test) {
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    open_with(test, &pair_noted_application);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    open_with(test, &evlink_pair_application);
    CHECK(test, evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_NOTE));
    CHECK(test, !evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_MARK));
    open_with(test, &evlink_pair_application);
    CHECK(test, evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_NOTE));
    CHECK(test, !evlink_prior_outlet(&g_host.links, ALPHA, ALPHA_MARK));
}

static void t_step_refused_is_a_prior_outlet_of_every_system(ctest_t *test) {
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    open_with(test, &evlink_pair_application);
    CHECK(test, evlink_prior_outlet(&g_host.links, ALPHA, EV_KIND_STEP_REFUSED));
    CHECK(test, evlink_prior_outlet(&g_host.links, BETA, EV_KIND_STEP_REFUSED));
}

static void t_last_step_group_skips_open_groups(ctest_t *test) {
    uint64_t group;
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    group = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    open_with(test, &evlink_pair_application);
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_host.links), group);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    group = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_emit(&g_host, BETA, BETA_TICK, 1), RAWFILE_OK);
    open_with(test, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_host.links), group);
}

CTEST_SUITE("evlink_outlets",
            {"prior_outlet_without_step_group_is_false", t_prior_outlet_without_step_group_is_false},
            {"prior_outlet_is_the_set_of_the_open_in_force_at_last_step_group",
             t_prior_outlet_is_the_set_of_the_open_in_force_at_last_step_group},
            {"prior_outlet_across_opens_without_step_group_between",
             t_prior_outlet_across_opens_without_step_group_between},
            {"prior_outlet_across_opens_with_step_group_between", t_prior_outlet_across_opens_with_step_group_between},
            {"step_refused_is_a_prior_outlet_of_every_system", t_step_refused_is_a_prior_outlet_of_every_system},
            {"last_step_group_skips_open_groups", t_last_step_group_skips_open_groups})
