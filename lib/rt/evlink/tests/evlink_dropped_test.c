#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { FILE_CAP = 16384, WIDE_LAST_ROUTE = 255, WIDE_LAST_SYSTEM = 15, WIDE_KIND = 2 * EV_SCOPE_KINDS,
       WIDE_OTHER_KIND = 3 * EV_SCOPE_KINDS };

static kit_host g_host;
static unsigned char g_before[FILE_CAP];
static unsigned char g_after[FILE_CAP];

static evlink_rc begin_on(uint16_t slot, const ev_application *application) {
    evlink_rc result = evlink_kit_walk(&g_host, kit_plan(slot, application), false);
    return result == EVLINK_OK ? evlink_begin(&g_host.links) : result;
}

static uint64_t last_event_offset(void) {
    return g_host.events[g_host.event_count - 1u].offset;
}

static bool read_file(unsigned char *into) {
    uint64_t size = link_kit_file_size();
    return size <= FILE_CAP && evlink_kit_read(0, into, (uint32_t)size);
}

static void marked_file(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
}

static void expect_dropped(ctest_t *test, uint16_t want_route, uint64_t want_offset) {
    uint16_t route = 0xFFFFu;
    uint64_t offset = 0;
    CHECK(test, evlink_dropped_at(&g_host.links, &route, &offset));
    CHECK_EQ_U64(test, route, want_route);
    CHECK_EQ_U64(test, offset, want_offset);
}

static void expect_nothing_dropped(ctest_t *test) {
    uint16_t route = 7;
    uint64_t offset = 9;
    CHECK(test, !evlink_dropped_at(&g_host.links, &route, &offset));
    CHECK_EQ_U64(test, route, 7);
    CHECK_EQ_U64(test, offset, 9);
}

static void t_removed_route_with_nothing_pending_opens(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_OK);
    expect_nothing_dropped(test);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 2);
}

static void t_one_pending_record_is_dropped_with_route_and_offset(ctest_t *test) {
    uint64_t size;
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    size = link_kit_file_size();
    CHECK(test, read_file(g_before));
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    expect_dropped(test, 1, last_event_offset());
    CHECK_EQ_U64(test, evlink_begin(&g_host.links), EVLINK_DROPPED);
    expect_dropped(test, 1, last_event_offset());
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 1);
    CHECK_EQ_U64(test, link_kit_file_size(), size);
    CHECK(test, read_file(g_after));
    CHECK_EQ_U64(test, memcmp(g_before, g_after, (size_t)size), 0);
}

static void t_removed_route_whose_records_all_lie_before_the_position_opens(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 8), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 3);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_OK);
    expect_nothing_dropped(test);
}

static void t_delivering_first_and_removing_in_the_next_build_opens(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_OK);
    expect_nothing_dropped(test);
}

static void t_a_new_route_into_another_target_does_not_save_the_removed_one(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_less_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &trio_moved_application), EVLINK_DROPPED);
    expect_dropped(test, 0, last_event_offset());
}

static void t_a_new_route_into_another_target_opens_once_delivered(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_less_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 4), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &trio_moved_application), EVLINK_OK);
    CHECK(test, !g_host.links.routes[0].known);
    CHECK_EQ_U64(test, g_host.links.routes[0].since, rawfile_synced_end(&g_host.file));
    expect_nothing_dropped(test);
}

static void t_a_removed_route_whose_source_system_is_gone_is_systems(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_less_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_SYSTEMS);
    expect_nothing_dropped(test);
}

static void t_replay_mode_is_unchanged(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(1, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 2);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 1);
    CHECK_EQ_U64(test, evlink_begin(&g_host.links), EVLINK_ARG);
    expect_nothing_dropped(test);
}

static void t_several_removed_routes_first_pending_record_on_the_second(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &trio_alone_application), EVLINK_DROPPED);
    expect_dropped(test, 2, last_event_offset());
}

static void t_the_first_pending_route_of_the_open_is_reported(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &trio_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &trio_alone_application), EVLINK_DROPPED);
    expect_dropped(test, 1, last_event_offset());
}

static void t_a_pending_record_exactly_at_since_is_dropped(ctest_t *test) {
    uint64_t imported;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, kit_create_import(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_end_import(&g_host, 2), RAWFILE_OK);
    imported = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_mark_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    CHECK_EQ_U64(test, last_event_offset(), imported);
    CHECK_EQ_U64(test, g_host.links.targets[BETA].next, imported);
    expect_dropped(test, 1, imported);
}

static void t_a_pending_record_exactly_at_the_target_position_is_dropped(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    CHECK(test, g_host.events[0].offset < g_host.events[1].offset);
    CHECK_EQ_U64(test, g_host.links.targets[BETA].next, g_host.events[1].offset);
    expect_dropped(test, 1, g_host.events[1].offset);
}

static void t_a_record_before_since_opens(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK(test, g_host.events[0].offset < g_host.links.routes[1].since);
    CHECK_EQ_U64(test, begin_on(0, &evlink_pair_application), EVLINK_OK);
    expect_nothing_dropped(test);
}

static void t_a_pending_record_in_the_last_group_is_dropped(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    CHECK(test, last_event_offset() < rawfile_synced_end(&g_host.file));
    expect_dropped(test, 1, last_event_offset());
}

static void t_a_record_in_a_torn_tail_is_not_counted(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    CHECK(test, kit_truncate_file(link_kit_file_size() - RAWFILE_COMMIT_BYTES));
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.event_count, 0);
    expect_nothing_dropped(test);
}

static void t_a_record_of_another_system_or_kind_is_not_pending(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, BETA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_OK);
    expect_nothing_dropped(test);
}

static void t_the_largest_open_with_every_route_removed_finds_the_last_route(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, evlink_wide_application())), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, WIDE_LAST_SYSTEM, WIDE_KIND, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, wide_bare_application()), EVLINK_DROPPED);
    expect_dropped(test, WIDE_LAST_ROUTE, last_event_offset());
}

static void t_the_largest_open_all_removed_nothing_pending_opens(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, evlink_wide_application())), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, WIDE_LAST_SYSTEM, WIDE_OTHER_KIND, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, wide_bare_application()), EVLINK_OK);
    expect_nothing_dropped(test);
}

static void t_dropped_at_is_false_unless_the_last_begin_dropped(ctest_t *test) {
    uint16_t route = 0;
    uint64_t offset = 0;
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, kit_plan(1, &evlink_pair_application), false), EVLINK_OK);
    expect_nothing_dropped(test);
    CHECK_EQ_U64(test, evlink_begin(&g_host.links), EVLINK_DROPPED);
    CHECK(test, !evlink_dropped_at(NULL, &route, &offset));
    CHECK(test, !evlink_dropped_at(&g_host.links, NULL, &offset));
    CHECK(test, !evlink_dropped_at(&g_host.links, &route, NULL));
    CHECK_EQ_U64(test, begin_on(0, &pair_marked_application), EVLINK_OK);
    expect_nothing_dropped(test);
}

static void t_dropped_at_survives_peeks_of_every_target(ctest_t *test) {
    evlink_delivery delivery;
    uint16_t target;
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    for (target = 0; target < 2; target++) {
        (void)evlink_peek(&g_host.links, target, &delivery);
        evlink_take(&g_host.links, target);
        (void)evlink_pending(&g_host.links, target);
        (void)evlink_peek(&g_host.links, target, &delivery);
        expect_dropped(test, 1, g_host.events[0].offset);
    }
}

static void t_dropped_at_is_cleared_by_the_next_begin(ctest_t *test) {
    marked_file(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_DROPPED);
    expect_dropped(test, 1, last_event_offset());
    g_host.links.args.replay = true;
    CHECK_EQ_U64(test, evlink_begin(&g_host.links), EVLINK_ARG);
    expect_dropped(test, 1, last_event_offset());
    g_host.links.args.replay = false;
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, kit_plan(0, &pair_marked_application), false), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_begin(&g_host.links), EVLINK_OK);
    expect_nothing_dropped(test);
}

static void t_dropped_at_answers_none_when_nothing_was_dropped(ctest_t *test) {
    marked_file(test);
    expect_nothing_dropped(test);
    CHECK_EQ_U64(test, begin_on(1, &evlink_pair_application), EVLINK_OK);
    expect_nothing_dropped(test);
    CHECK_EQ_U64(test, g_host.links.dropped_offset, 0);
    CHECK(test, !g_host.links.dropped);
}

CTEST_SUITE("evlink_dropped", {"removed_route_with_nothing_pending_opens", t_removed_route_with_nothing_pending_opens},
            {"one_pending_record_is_dropped_with_route_and_offset", t_one_pending_record_is_dropped_with_route_and_offset},
            {"removed_route_whose_records_all_lie_before_the_position_opens", t_removed_route_whose_records_all_lie_before_the_position_opens},
            {"delivering_first_and_removing_in_the_next_build_opens", t_delivering_first_and_removing_in_the_next_build_opens},
            {"a_new_route_into_another_target_does_not_save_the_removed_one", t_a_new_route_into_another_target_does_not_save_the_removed_one},
            {"a_new_route_into_another_target_opens_once_delivered", t_a_new_route_into_another_target_opens_once_delivered},
            {"a_removed_route_whose_source_system_is_gone_is_systems", t_a_removed_route_whose_source_system_is_gone_is_systems},
            {"replay_mode_is_unchanged", t_replay_mode_is_unchanged},
            {"several_removed_routes_first_pending_record_on_the_second", t_several_removed_routes_first_pending_record_on_the_second},
            {"the_first_pending_route_of_the_open_is_reported", t_the_first_pending_route_of_the_open_is_reported},
            {"a_pending_record_exactly_at_since_is_dropped", t_a_pending_record_exactly_at_since_is_dropped},
            {"a_pending_record_exactly_at_the_target_position_is_dropped", t_a_pending_record_exactly_at_the_target_position_is_dropped},
            {"a_record_before_since_opens", t_a_record_before_since_opens},
            {"a_pending_record_in_the_last_group_is_dropped", t_a_pending_record_in_the_last_group_is_dropped},
            {"a_record_in_a_torn_tail_is_not_counted", t_a_record_in_a_torn_tail_is_not_counted},
            {"a_record_of_another_system_or_kind_is_not_pending", t_a_record_of_another_system_or_kind_is_not_pending},
            {"the_largest_open_with_every_route_removed_finds_the_last_route", t_the_largest_open_with_every_route_removed_finds_the_last_route},
            {"the_largest_open_all_removed_nothing_pending_opens", t_the_largest_open_all_removed_nothing_pending_opens},
            {"dropped_at_is_false_unless_the_last_begin_dropped", t_dropped_at_is_false_unless_the_last_begin_dropped},
            {"dropped_at_survives_peeks_of_every_target", t_dropped_at_survives_peeks_of_every_target},
            {"dropped_at_is_cleared_by_the_next_begin", t_dropped_at_is_cleared_by_the_next_begin},
            {"dropped_at_answers_none_when_nothing_was_dropped", t_dropped_at_answers_none_when_nothing_was_dropped})
