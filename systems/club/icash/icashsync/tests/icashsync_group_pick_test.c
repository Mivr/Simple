#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

enum { CATEGORY_KEY = 1, LOCAL_ITEM_KEY = 2, LOCAL_ITEM_CHANGE = 9 };

static icash_started_t g_pick;

static icash_slice_t *sync_slice(void) {
    return &sfx_world.sync;
}

static uint16_t op_at(int64_t now) {
    memset(&g_pick, 0, sizeof g_pick);
    if (!icash_pick(&sfx_world.sync, &sfx_world.pos, &sfx_world.sales, &sfx_world.cal, now, &g_pick)) {
        return ICASH_OP_NONE;
    }
    return g_pick.op;
}

static void quiet_after_a_pull(void) {
    sfx_reset();
    sfx_quiet(SFX_EVENING);
}

static bool wanted_of_tick(int64_t now, club_net_wanted_t *wanted) {
    ev_t tick = sfx_tick(now);
    const ev_t *found;
    (void)sfx_react(&tick);
    found = sfx_find(CLUB_NET_WANTED);
    if (found == NULL) return false;
    memcpy(wanted, found->p.b, sizeof *wanted);
    return true;
}

static void t_the_new_fields_take_three_of_the_reserved_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(icash_slice_t), 4368);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, pull_phase), 263);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, groups_listed), 264);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, groups_before_push), 265);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, reserved), 266);
    CHECK_EQ_U64(t, sizeof sfx_world.sync.reserved, 6);
    CHECK_EQ_U64(t, ICASH_PHASE_GROUPS, 0);
    CHECK_EQ_U64(t, ICASH_PHASE_ITEMS, 1);
    CHECK_EQ_U64(t, ICASH_GROUP_PAGES_MAX, 2);
}

static void t_the_first_tick_from_a_zeroed_slice_asks_for_the_group_list(ctest_t *t) {
    club_net_wanted_t wanted;
    icash_arg_t arg;
    sfx_reset();
    sync_slice()->sort_off = 1;
    CHECK(t, wanted_of_tick(SFX_EVENING, &wanted));
    memcpy(&arg, wanted.arg, sizeof arg);
    CHECK_EQ_U64(t, wanted.op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, wanted.deadline_ms, ICASH_DEADLINE_LIST_MS);
    CHECK_EQ_U64(t, arg.offset, 0);
    CHECK_EQ_U64(t, arg.prev_id, 0);
    CHECK_EQ_U64(t, arg.count, 0);
    CHECK_EQ_U64(t, arg.flags, 0);
    CHECK_EQ_U64(t, arg.group, 0);
}

static void t_a_running_group_list_continues_with_its_cursor(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    s->pull_active = 1;
    s->pull_phase = ICASH_PHASE_GROUPS;
    s->pull_offset = 100;
    s->pull_prev = 77;
    s->pull_count = 98;
    s->pull_unsorted = 1;
    s->sort_off = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, g_pick.arg.offset, 100);
    CHECK_EQ_U64(t, g_pick.arg.prev_id, 77);
    CHECK_EQ_U64(t, g_pick.arg.count, 98);
    CHECK_EQ_U64(t, g_pick.arg.flags, ICASH_ARG_UNSORTED);
    s->pull_phase = ICASH_PHASE_ITEMS;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, g_pick.arg.flags, ICASH_ARG_SORT_OFF | ICASH_ARG_UNSORTED);
}

static void t_a_category_add_goes_out_before_product_pushes_once_a_list_was_read(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    quiet_after_a_pull();
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_ADD);
    sfx_pos_category_add(SFX_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials");
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ADD);
    s->groups_listed = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(t, g_pick.arg.id, SFX_CATEGORY_CHANGE);
    CHECK_EQ_U64(t, g_pick.arg.rev, 1);
    CHECK_EQ_U64(t, g_pick.arg.group, 0);
    s->groups_before_push = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ADD);
    s->groups_before_push = 0;
    s->pull_active = 1;
    s->pull_phase = ICASH_PHASE_ITEMS;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ITEMS);
    s->pull_phase = ICASH_PHASE_GROUPS;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_GROUPS);
}

static void t_a_product_for_a_new_category_waits_for_the_category(ctest_t *t) {
    quiet_after_a_pull();
    sfx_pos_category_add(SFX_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials");
    sfx_pos_add_into(LOCAL_ITEM_CHANGE, LOCAL_ITEM_KEY, POS_GROUP_LOCAL + CATEGORY_KEY);
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_NONE);
    sync_slice()->groups_listed = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(t, g_pick.arg.id, SFX_CATEGORY_CHANGE);
}

static void t_a_category_update_carries_the_outside_id_and_a_write_deadline(ctest_t *t) {
    club_net_wanted_t wanted;
    icash_arg_t arg;
    quiet_after_a_pull();
    sync_slice()->groups_listed = 1;
    sfx_pos_category(SFX_GROUP, "Invented Beers", 0);
    sfx_pos_category_update(SFX_CATEGORY_CHANGE, 3, SFX_GROUP, "Пиво");
    CHECK(t, wanted_of_tick(SFX_EVENING, &wanted));
    memcpy(&arg, wanted.arg, sizeof arg);
    CHECK_EQ_U64(t, wanted.op, ICASH_OP_GROUP_UPDATE);
    CHECK_EQ_U64(t, wanted.deadline_ms, ICASH_DEADLINE_MS);
    CHECK_EQ_U64(t, arg.id, SFX_CATEGORY_CHANGE);
    CHECK_EQ_U64(t, arg.rev, 3);
    CHECK_EQ_U64(t, arg.group, SFX_GROUP);
}

static void t_an_update_that_cannot_be_sent_is_not_picked(ctest_t *t) {
    quiet_after_a_pull();
    sync_slice()->groups_listed = 1;
    sfx_pos_category(SFX_GROUP, "Invented Beers", POS_CATEGORY_FLAG_EXTRAS);
    sfx_pos_category_update(SFX_CATEGORY_CHANGE, 1, SFX_GROUP, "Invented Lagers");
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_NONE);
}

static uint8_t note_for_refused_build(uint16_t op, uint32_t id, uint32_t rev, uint32_t group) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    ev_t done;
    icash_ended_t ended;
    arg.id = id;
    arg.rev = rev;
    arg.group = group;
    sync_slice()->op = 0;
    sfx_in_flight(op, &arg);
    done = sfx_net_done(sync_slice()->call, op, CLUB_NET_REFUSED, 0, NULL, SFX_EVENING + 1);
    if (sfx_react(&done) != 1) return 0xFF;
    memcpy(&ended, sfx_out.ev[0].p.b, sizeof ended);
    return ended.note;
}

static void t_a_refused_build_of_a_category_write_is_stale_once_it_moved_on(ctest_t *t) {
    sfx_reset();
    sfx_pos_category(SFX_GROUP, "Invented Beers", 0);
    sfx_pos_category_update(SFX_CATEGORY_CHANGE, 2, SFX_GROUP, "Invented Lagers");
    sfx_pos_category_add(SFX_CATEGORY_CHANGE + 1u, 1, CATEGORY_KEY, "Invented Specials");
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_UPDATE, SFX_CATEGORY_CHANGE, 2, SFX_GROUP),
                 ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_ADD, SFX_CATEGORY_CHANGE + 1u, 1, 0),
                 ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_UPDATE, SFX_CATEGORY_CHANGE, 1, SFX_GROUP), ICASH_NOTE_STALE);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_UPDATE, SFX_CATEGORY_CHANGE, 2, SFX_GROUP + 1u),
                 ICASH_NOTE_STALE);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_ADD, SFX_CATEGORY_CHANGE, 2, 0), ICASH_NOTE_STALE);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_UPDATE, 99, 1, SFX_GROUP), ICASH_NOTE_STALE);
    sfx_pos_category(SFX_GROUP, "Invented Beers", POS_CATEGORY_FLAG_EXTRAS);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_UPDATE, SFX_CATEGORY_CHANGE, 2, SFX_GROUP), ICASH_NOTE_STALE);
    sfx_pos_category_failed(SFX_CATEGORY_CHANGE + 1u, 1);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_GROUP_ADD, SFX_CATEGORY_CHANGE + 1u, 1, 0), ICASH_NOTE_STALE);
}

static void t_a_refused_build_of_a_product_for_a_new_category_is_stale(ctest_t *t) {
    sfx_reset();
    sfx_pos_category_add(SFX_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials");
    sfx_pos_add_into(LOCAL_ITEM_CHANGE, LOCAL_ITEM_KEY, POS_GROUP_LOCAL + CATEGORY_KEY);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_ADD, LOCAL_ITEM_CHANGE, 1, 0), ICASH_NOTE_STALE);
    sfx_pos_add_into(LOCAL_ITEM_CHANGE + 1u, LOCAL_ITEM_KEY + 1u, 0);
    CHECK_EQ_U64(t, note_for_refused_build(ICASH_OP_ADD, LOCAL_ITEM_CHANGE + 1u, 1, 0), ICASH_NOTE_NOT_CONFIGURED);
}

static void t_the_counts_include_category_changes(ctest_t *t) {
    club_sync_status_t status;
    ev_t tick = sfx_tick(SFX_EVENING);
    sfx_reset();
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_ADD);
    sfx_pos_category_add(SFX_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials");
    sfx_pos_category(SFX_GROUP, "Invented Beers", 0);
    sfx_pos_category_update(SFX_CATEGORY_CHANGE + 1u, 1, SFX_GROUP, "Invented Lagers");
    sfx_pos_category_failed(SFX_CATEGORY_CHANGE + 1u, 1);
    (void)sfx_step(&tick);
    CHECK_EQ_U64(t, sync_slice()->waiting, 2);
    CHECK_EQ_U64(t, sync_slice()->failed, 1);
    CHECK(t, icash_status(sync_slice(), &status));
    CHECK_EQ_U64(t, status.waiting_changes, 2);
    CHECK_EQ_U64(t, status.failed_changes, 1);
}

CTEST_SUITE("icashsync_group_pick",
            {"the_new_fields_take_three_of_the_reserved_bytes", t_the_new_fields_take_three_of_the_reserved_bytes},
            {"the_first_tick_from_a_zeroed_slice_asks_for_the_group_list",
             t_the_first_tick_from_a_zeroed_slice_asks_for_the_group_list},
            {"a_running_group_list_continues_with_its_cursor", t_a_running_group_list_continues_with_its_cursor},
            {"a_category_add_goes_before_product_pushes_after_a_list",
             t_a_category_add_goes_out_before_product_pushes_once_a_list_was_read},
            {"a_product_for_a_new_category_waits_for_the_category",
             t_a_product_for_a_new_category_waits_for_the_category},
            {"a_category_update_carries_the_outside_id_and_write_deadline",
             t_a_category_update_carries_the_outside_id_and_a_write_deadline},
            {"an_update_that_cannot_be_sent_is_not_picked", t_an_update_that_cannot_be_sent_is_not_picked},
            {"a_refused_category_build_is_stale_once_it_moved_on",
             t_a_refused_build_of_a_category_write_is_stale_once_it_moved_on},
            {"a_refused_build_of_a_product_for_a_new_category_is_stale",
             t_a_refused_build_of_a_product_for_a_new_category_is_stale},
            {"the_counts_include_category_changes", t_the_counts_include_category_changes})
