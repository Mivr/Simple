#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static char text[512];

static void add_change(outside_money_money *money, uint32_t slot, uint8_t state) {
    money->pos.changes[slot].change = slot + 1u;
    money->pos.changes[slot].state = state;
}

static void add_category(outside_money_money *money, uint32_t slot, uint8_t state) {
    money->pos.groups[slot].group = slot + 10u;
    money->pos.categories[slot].change = slot + 1u;
    money->pos.categories[slot].state = state;
}

static void add_entry(outside_venue_venue *venue, uint32_t slot, uint8_t state) {
    outside_venue_entry *entry = &venue->reservations.entries[slot];
    entry->state = state;
    entry->request.change = slot + 1u;
    entry->request.resv[0] = (uint8_t)(slot + 1u);
}

static bool line_of(char *buffer, size_t capacity) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, SYNC_SYSTEM_POS);
    core_str_t shown;
    bool is_error = true;
    if (sync_view_bench_deliver(&answered, "", false) != EVTEST_OK || !sync_view_bench_rendered(&shown, &is_error)) return false;
    if (shown.len >= capacity) return false;
    memcpy(buffer, shown.ptr, shown.len + 1u);
    return !is_error;
}

static void t_pos_counts_its_changes_and_its_categories(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    add_change(view_bench_money(), 0, POS_STATE_WAITING);
    add_change(view_bench_money(), 1, POS_STATE_FAILED);
    add_change(view_bench_money(), 2, POS_STATE_WAITING);
    add_category(view_bench_money(), 0, POS_STATE_WAITING);
    add_category(view_bench_money(), 1, POS_STATE_FAILED);
    add_category(view_bench_money(), 2, POS_STATE_FAILED);
    CHECK_EQ_I64(test, view_bench_publish_money(), EVTEST_OK);
    CHECK(test, line_of(text, sizeof text));
    CHECK_EQ_STR(test, text,
                 "Requested a sync of pos; it runs in the background.\n"
                 "pos: last successful pull never; last failure none; waiting changes 3; failed changes 3; idle.\n");
}

static void t_website_counts_its_waiting_and_failed_reservation_changes(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, SYNC_SYSTEM_D1);
    view_bench_reply reply = {.is_error = false,
                              .text = "Requested a sync of website; it runs in the background.\n"
                                      "website: last successful pull never; last failure none; waiting changes 2; failed changes 1; idle.\n"};
    CHECK(test, sync_view_bench_open());
    add_entry(view_bench_venue(), 0, OUTSIDE_VENUE_ENTRY_WAITING);
    add_entry(view_bench_venue(), 1, OUTSIDE_VENUE_ENTRY_WAITING);
    add_entry(view_bench_venue(), 2, OUTSIDE_VENUE_ENTRY_FAILED);
    add_entry(view_bench_venue(), 3, OUTSIDE_VENUE_ENTRY_APPLIED);
    CHECK_EQ_I64(test, view_bench_publish_venue(), EVTEST_OK);
    CHECK(test, sync_view_bench_reply_is(&answered, "", &reply));
}

static void t_access_and_viva_have_no_changes_to_send(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, SYNC_SYSTEM_ACCESS | SYNC_SYSTEM_VIVA);
    view_bench_reply reply = {.is_error = false,
                              .text = "Requested a sync of access, viva; it runs in the background.\n"
                                      "access: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                                      "viva: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"};
    CHECK(test, sync_view_bench_open());
    add_change(view_bench_money(), 0, POS_STATE_WAITING);
    add_entry(view_bench_venue(), 0, OUTSIDE_VENUE_ENTRY_WAITING);
    CHECK_EQ_I64(test, view_bench_publish_money(), EVTEST_OK);
    CHECK_EQ_I64(test, view_bench_publish_venue(), EVTEST_OK);
    CHECK(test, sync_view_bench_reply_is(&answered, "", &reply));
}

static void t_a_failed_mark_with_a_waiting_change_is_not_counted_failed(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, SYNC_SYSTEM_D1);
    view_bench_reply reply = {.is_error = false,
                              .text = "Requested a sync of website; it runs in the background.\n"
                                      "website: last successful pull never; last failure none; waiting changes 1; failed changes 0; idle.\n"};
    CHECK(test, sync_view_bench_open());
    add_entry(view_bench_venue(), 0, OUTSIDE_VENUE_ENTRY_FAILED);
    add_entry(view_bench_venue(), 1, OUTSIDE_VENUE_ENTRY_WAITING);
    view_bench_venue()->reservations.entries[1].request.resv[0] = 1;
    view_bench_venue()->reservations.entries[1].request.fields = 1;
    CHECK_EQ_I64(test, view_bench_publish_venue(), EVTEST_OK);
    CHECK(test, sync_view_bench_reply_is(&answered, "", &reply));
}

static void t_the_largest_counts_are_shown_whole(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) add_change(view_bench_money(), slot, POS_STATE_FAILED);
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) add_category(view_bench_money(), slot, POS_STATE_WAITING);
    CHECK_EQ_I64(test, view_bench_publish_money(), EVTEST_OK);
    CHECK(test, line_of(text, sizeof text));
    CHECK(test, strstr(text, "waiting changes 64; failed changes 256; idle.\n") != NULL);
}

CTEST_SUITE("sync_view_counts",
            {"pos_counts_its_changes_and_its_categories", t_pos_counts_its_changes_and_its_categories},
            {"website_counts_its_waiting_and_failed_reservation_changes", t_website_counts_its_waiting_and_failed_reservation_changes},
            {"access_and_viva_have_no_changes_to_send", t_access_and_viva_have_no_changes_to_send},
            {"a_failed_mark_with_a_waiting_change_is_not_counted_failed", t_a_failed_mark_with_a_waiting_change_is_not_counted_failed},
            {"the_largest_counts_are_shown_whole", t_the_largest_counts_are_shown_whole})
