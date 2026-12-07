#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

static kit_host g_host;
static evlink g_links;
static rawfile g_closed;
static _Alignas(8) unsigned char g_windows[2 * (uint32_t)KIT_WINDOW_BYTES + 8];

static uint64_t pair_file_with_notes(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 8), RAWFILE_OK);
    return rawfile_synced_end(&g_host.file);
}

static void t_known_route_keeps_its_since(ctest_t *test) {
    pair_file_with_notes(test);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK(test, g_host.links.routes[0].known);
    CHECK_EQ_U64(test, g_host.links.routes[0].since, 64);
}

static void t_new_route_starts_at_end_of_file(ctest_t *test) {
    uint64_t end = pair_file_with_notes(test);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 2);
    CHECK_EQ_U64(test, g_host.links.routes[0].since, 64);
    CHECK(test, !g_host.links.routes[1].known);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, end);
}

static void t_new_target_starts_at_end_of_file(ctest_t *test) {
    uint64_t end = pair_file_with_notes(test);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &trio_application)), EVLINK_OK);
    CHECK(test, g_host.links.targets[GAMMA].known);
    CHECK_EQ_U64(test, g_host.links.targets[GAMMA].next, end);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, end);
    CHECK_EQ_U64(test, g_host.links.routes[2].since, end);
}

static void t_backfill_route_into_new_system_starts_at_first_record(ctest_t *test) {
    pair_file_with_notes(test);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, 64);
    CHECK_EQ_U64(test, g_host.links.targets[GAMMA].next, 64);
}

static void t_backfill_route_into_new_system_starts_after_import(ctest_t *test) {
    uint64_t imported;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, kit_create_import(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_end_import(&g_host, 2), RAWFILE_OK);
    imported = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_import_end(&g_host.links), imported);
    CHECK(test, imported < rawfile_synced_end(&g_host.file));
    CHECK_EQ_U64(test, g_host.links.routes[0].since, imported);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, imported);
    CHECK_EQ_U64(test, g_host.links.targets[GAMMA].next, imported);
    CHECK_EQ_U64(test, g_host.links.targets[BETA].next, imported);
}

static void t_backfill_route_into_known_system_is_refused(ctest_t *test) {
    uint64_t size;
    pair_file_with_notes(test);
    size = link_kit_file_size();
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_mark_backfill_application)), EVLINK_BACKFILL);
    CHECK_EQ_U64(test, link_kit_file_size(), size);
}

static void t_backfill_route_into_known_system_is_kept_once_listed(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_mark_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, 64);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_mark_backfill_application)), EVLINK_OK);
    CHECK(test, g_host.links.routes[1].known);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, 64);
}

static void t_begin_grows_starts_by_one(ctest_t *test) {
    const evplan *plan;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 1);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, plan, false), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 1);
    CHECK_EQ_U64(test, kit_write_open(&g_host), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 2);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 3);
}

static void t_begin_in_replay_mode_is_arg(ctest_t *test) {
    const evplan *plan;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, link_kit_replay(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_begin(&g_host.links), EVLINK_ARG);
    CHECK_EQ_U64(test, evlink_begin(NULL), EVLINK_ARG);
}

static void t_unfinished_import_refuses_begin(ctest_t *test) {
    uint64_t size;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, kit_create_import(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, BETA, BETA_TICK, 1), RAWFILE_OK);
    size = link_kit_file_size();
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_IMPORT);
    CHECK_EQ_U64(test, link_kit_file_size(), size);
    CHECK_EQ_U64(test, evlink_import_end(&g_host.links), 0);
}

static void t_init_refuses_null_arguments(ctest_t *test) {
    const evplan *plan;
    evlink_args args;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &evlink_pair_application);
    args = (evlink_args){plan, &g_closed, g_windows, KIT_WINDOW_BYTES, false};
    CHECK(test, evlink_init(&g_links, &args));
    CHECK(test, !evlink_init(NULL, &args));
    CHECK(test, !evlink_init(&g_links, NULL));
    args = (evlink_args){NULL, &g_closed, g_windows, KIT_WINDOW_BYTES, false};
    CHECK(test, !evlink_init(&g_links, &args));
    args = (evlink_args){plan, NULL, g_windows, KIT_WINDOW_BYTES, false};
    CHECK(test, !evlink_init(&g_links, &args));
    args = (evlink_args){plan, &g_closed, NULL, KIT_WINDOW_BYTES, false};
    CHECK(test, !evlink_init(&g_links, &args));
}

static void t_init_refuses_unusable_windows(ctest_t *test) {
    const evplan *plan;
    evlink_args args;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &evlink_pair_application);
    args = (evlink_args){plan, &g_closed, g_windows + 4, KIT_WINDOW_BYTES, false};
    CHECK(test, !evlink_init(&g_links, &args));
    args = (evlink_args){plan, &g_closed, g_windows, KIT_WINDOW_BYTES - 8, false};
    CHECK(test, !evlink_init(&g_links, &args));
    args = (evlink_args){plan, &g_closed, g_windows, KIT_WINDOW_BYTES + 4, false};
    CHECK(test, !evlink_init(&g_links, &args));
    args = (evlink_args){plan, &g_closed, g_windows, KIT_WINDOW_BYTES + 8, false};
    CHECK(test, evlink_init(&g_links, &args));
}

static void t_init_starts_every_route_and_target_unknown(ctest_t *test) {
    evlink_args args;
    CHECK(test, link_kit_start());
    args = (evlink_args){kit_plan(0, &trio_application), &g_closed, g_windows, KIT_WINDOW_BYTES, false};
    CHECK(test, evlink_init(&g_links, &args));
    CHECK_EQ_U64(test, g_links.route_count, 3);
    CHECK(test, !g_links.routes[0].known && !g_links.routes[2].known);
    CHECK(test, !g_links.targets[ALPHA].known && !g_links.targets[GAMMA].known);
    CHECK_EQ_U64(test, evlink_starts(&g_links), 0);
    CHECK_EQ_U64(test, evlink_import_end(&g_links), 0);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_links), 0);
    args.replay = true;
    CHECK(test, evlink_init(&g_links, &args));
    CHECK_EQ_U64(test, g_links.route_count, 0);
    CHECK_EQ_U64(test, evlink_starts(NULL) + evlink_import_end(NULL) + evlink_last_step_group(NULL), 0);
}

CTEST_SUITE("evlink_begin", {"known_route_keeps_its_since", t_known_route_keeps_its_since},
            {"new_route_starts_at_end_of_file", t_new_route_starts_at_end_of_file},
            {"new_target_starts_at_end_of_file", t_new_target_starts_at_end_of_file},
            {"backfill_route_into_new_system_starts_at_first_record",
             t_backfill_route_into_new_system_starts_at_first_record},
            {"backfill_route_into_new_system_starts_after_import",
             t_backfill_route_into_new_system_starts_after_import},
            {"backfill_route_into_known_system_is_refused", t_backfill_route_into_known_system_is_refused},
            {"backfill_route_into_known_system_is_kept_once_listed",
             t_backfill_route_into_known_system_is_kept_once_listed},
            {"begin_grows_starts_by_one", t_begin_grows_starts_by_one},
            {"begin_in_replay_mode_is_arg", t_begin_in_replay_mode_is_arg},
            {"unfinished_import_refuses_begin", t_unfinished_import_refuses_begin},
            {"init_refuses_null_arguments", t_init_refuses_null_arguments},
            {"init_refuses_unusable_windows", t_init_refuses_unusable_windows},
            {"init_starts_every_route_and_target_unknown", t_init_starts_every_route_and_target_unknown})
