#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

enum { CALENDAR_PUBLISHED = 1, CALENDAR_COMPLETED = 2 };

static bool may_start(const icash_sync_sync *sync, const icash_sync_clock *clock) {
    if (clock->now_utc <= 0 || sync->operation != ICASH_SYNC_OPERATION_NONE) return false;
    if (!icash_sync_count_over(sync, ICASH_SYNC_COUNT_RETRY, clock->step_s)) return false;
    return sync->not_configured == 0 || icash_sync_count_over(sync, ICASH_SYNC_COUNT_CONFIG, clock->step_s);
}

static bool window_over(int64_t window_utc, int64_t now_utc) {
    if (now_utc < INT64_MIN + ICASH_SYNC_DETAIL_WINDOW_S) return false;
    return now_utc - ICASH_SYNC_DETAIL_WINDOW_S >= window_utc;
}

bool icash_sync_detail_due(const icash_sync_sync *sync, const icash_sync_clock *clock) {
    if (sync->queue_len == 0 || !icash_sync_count_over(sync, ICASH_SYNC_COUNT_PAUSE, clock->step_s)) return false;
    return sync->detail_calls < ICASH_SYNC_DETAIL_BUDGET || window_over(sync->detail_window_utc, clock->now_utc);
}

static bool page_waits_for_details(const icash_sync_sync *sync, const icash_sync_clock *clock) {
    uint32_t room = ICASH_SYNC_QUEUE_CAP - ICASH_SYNC_PAGE_ROWS;
    return sync->queue_len > room && icash_sync_detail_due(sync, clock);
}

static bool event_started(const calendar_event_set *core, int64_t now_utc) {
    if (core->start_utc < INT64_MIN + ICASH_SYNC_EVENT_LEAD_S) return true;
    return now_utc >= core->start_utc - ICASH_SYNC_EVENT_LEAD_S;
}

static bool event_not_over(const calendar_event_set *core, int64_t now_utc) {
    if (core->end_utc > INT64_MAX - ICASH_SYNC_EVENT_TAIL_S) return true;
    return now_utc < core->end_utc + ICASH_SYNC_EVENT_TAIL_S;
}

static bool event_open(const calendar_event_set *core, int64_t now_utc) {
    if (core->brand == 0) return false;
    if (core->status != CALENDAR_PUBLISHED && core->status != CALENDAR_COMPLETED) return false;
    return event_started(core, now_utc) && event_not_over(core, now_utc);
}

static bool calendar_open(const outside_venue_venue *venue, int64_t now_utc) {
    const outside_venue_event *found[ICASH_SYNC_EVENTS_SCAN];
    outside_venue_span span;
    size_t count;
    if (now_utc == INT64_MAX) return false;
    span.from_utc = now_utc;
    span.to_utc = now_utc + 1;
    count = outside_venue_events_between(venue, &span, found, ICASH_SYNC_EVENTS_SCAN);
    for (size_t index = 0; index < count; index++) {
        if (event_open(&found[index]->core, now_utc)) return true;
    }
    return false;
}

bool icash_sync_running(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc) {
    if (sync == NULL || now_utc <= 0) return false;
    if (sync->newest_utc > 0 && now_utc - sync->newest_utc < ICASH_SYNC_ACTIVE_S) return true;
    return venue != NULL && calendar_open(venue, now_utc);
}

static uint8_t sort_flags(const icash_sync_sync *sync, bool unsorted) {
    return (uint8_t)((sync->sort_off != 0 ? ICASH_ARG_SORT_OFF : 0) | (unsorted ? ICASH_ARG_UNSORTED : 0));
}

static bool next_page(const icash_sync_sync *sync, icash_sync_plan *pick) {
    icash_arg *arg = &pick->arg;
    bool groups = sync->pull_phase == ICASH_SYNC_PHASE_GROUPS;
    pick->operation = groups ? ICASH_OP_GROUPS : ICASH_OP_ITEMS;
    arg->offset = sync->pull_offset;
    arg->prev_id = sync->pull_prev;
    arg->count = sync->pull_count;
    if (groups) arg->flags = sync->pull_unsorted != 0 ? (uint8_t)ICASH_ARG_UNSORTED : 0;
    else arg->flags = sort_flags(sync, sync->pull_unsorted != 0);
    return true;
}

bool icash_sync_pull_first_page(icash_sync_plan *pick) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_GROUPS;
    arg->offset = 0;
    arg->prev_id = 0;
    arg->count = 0;
    arg->flags = 0;
    return true;
}

static bool completed(const icash_sync_sync *sync, icash_sync_plan *pick, int64_t from_utc, uint32_t offset) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_COMPLETED;
    arg->from_utc = from_utc;
    arg->offset = offset;
    arg->mark_utc = offset == 0 && sync->queue_len == 0 ? sync->mark_utc : 0;
    return true;
}

static bool deleted(icash_sync_plan *pick, int64_t from_utc, uint32_t offset) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_DELETED;
    arg->from_utc = from_utc;
    arg->offset = offset;
    return true;
}

static bool open_list(icash_sync_plan *pick, uint32_t offset, uint32_t prev, bool unsorted) {
    icash_arg *arg = &pick->arg;
    pick->operation = ICASH_OP_OPEN;
    arg->offset = offset;
    arg->prev_id = prev;
    arg->flags = unsorted ? (uint8_t)ICASH_ARG_UNSORTED : 0;
    return true;
}

static bool pick_write(const icash_sync_sync *sync, const icash_sync_world *world, icash_sync_plan *pick) {
    if (world->money == NULL) return false;
    return icash_sync_pick_category(sync, world->money, pick) || icash_sync_pick_push(sync, world->money, pick);
}

static bool pick_running(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                         icash_sync_plan *pick) {
    if (sync->pull_active != 0) return next_page(sync, pick);
    if (pick_write(sync, world, pick)) return true;
    if (sync->pass_active != 0 && !page_waits_for_details(sync, clock)) {
        return completed(sync, pick, sync->pass_from_utc, sync->pass_offset);
    }
    if (sync->pass_active != 0) return false;
    if (sync->deleted_active != 0) return deleted(pick, sync->deleted_from_utc, sync->deleted_offset);
    if (sync->open_active != 0) return open_list(pick, sync->open_offset, sync->open_prev, sync->open_unsorted != 0);
    return false;
}

static int64_t pass_from(const outside_money_money *money) {
    int64_t taken = outside_money_sales_taken_up_to(money);
    if (taken <= 0) return 0;
    return taken - ICASH_SYNC_OVERLAP_S > 1 ? taken - ICASH_SYNC_OVERLAP_S : 1;
}

static bool pass_due(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock) {
    uint32_t count = ICASH_SYNC_COUNT_PASS_IDLE;
    if (sync->pass_wanted != 0) return true;
    if (icash_sync_running(sync, world->venue, clock->now_utc)) count = ICASH_SYNC_COUNT_PASS_RUNNING;
    return icash_sync_count_over(sync, count, clock->step_s);
}

static bool side_due(const icash_sync_sync *sync, uint8_t wanted, uint32_t count, uint32_t step_s) {
    return wanted != 0 || icash_sync_count_over(sync, count, step_s);
}

static bool pick_due(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                     icash_sync_plan *pick) {
    if (icash_sync_detail_due(sync, clock)) {
        pick->operation = ICASH_OP_RECEIPT;
        pick->arg.item_id = icash_sync_queue_head(sync);
        return true;
    }
    if (side_due(sync, sync->pull_wanted, ICASH_SYNC_COUNT_PULL, clock->step_s)) return icash_sync_pull_first_page(pick);
    if (pass_due(sync, world, clock)) return completed(sync, pick, pass_from(world->money), 0);
    if (side_due(sync, sync->deleted_wanted, ICASH_SYNC_COUNT_DELETED, clock->step_s)) {
        return deleted(pick, clock->now_utc - ICASH_SYNC_DELETED_WINDOW_S, 0);
    }
    if (side_due(sync, sync->open_wanted, ICASH_SYNC_COUNT_OPEN, clock->step_s)) return open_list(pick, 0, 0, false);
    return false;
}

static uint32_t next_call(uint32_t call) {
    return call == UINT32_MAX ? 1u : call + 1u;
}

bool icash_sync_pick(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                     icash_started *chosen) {
    icash_sync_plan pick;
    if (sync == NULL || world == NULL || clock == NULL || chosen == NULL || !may_start(sync, clock)) return false;
    memset(&pick, 0, sizeof pick);
    pick.arg.now_utc = clock->now_utc;
    if (!pick_running(sync, world, clock, &pick) && !pick_due(sync, world, clock, &pick)) return false;
    memset(chosen, 0, sizeof *chosen);
    chosen->call = next_call(sync->call);
    chosen->operation = pick.operation;
    memcpy(chosen->arg, &pick.arg, sizeof pick.arg);
    return true;
}
