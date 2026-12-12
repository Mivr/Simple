#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

enum { ALL_FRESH = (1u << ICASH_SYNC_COUNTS) - 1u, CALENDAR_PUBLISHED = 1, CALENDAR_COMPLETED = 2 };

static const uint32_t no_work = UINT32_MAX;

typedef struct icash_sync_wait {
    uint32_t seconds;
    bool data_time;
} icash_sync_wait;

static icash_sync_wait plain(uint32_t seconds) {
    return (icash_sync_wait){.seconds = seconds, .data_time = false};
}

static icash_sync_wait larger(icash_sync_wait first, icash_sync_wait second) {
    if (first.seconds != second.seconds) return first.seconds > second.seconds ? first : second;
    return (icash_sync_wait){.seconds = first.seconds, .data_time = first.data_time && second.data_time};
}

static icash_sync_wait smaller(icash_sync_wait first, icash_sync_wait second) {
    if (first.seconds != second.seconds) return first.seconds < second.seconds ? first : second;
    return (icash_sync_wait){.seconds = first.seconds, .data_time = first.data_time && second.data_time};
}

static icash_sync_wait data_wait(int64_t until_utc, int64_t now_utc) {
    icash_sync_wait wait = {.seconds = 0, .data_time = true};
    if (until_utc <= now_utc) return wait;
    wait.seconds = clockwake_data(until_utc - now_utc, true).seconds;
    return wait;
}

static icash_sync_wait left_or_wanted(const icash_sync_sync *sync, uint8_t wanted, uint32_t count) {
    return plain(wanted != 0 ? 0u : sync->left_s[count]);
}

static bool opens_later(const calendar_event_set *core, int64_t now_utc) {
    if (core->brand == 0 || (core->status != CALENDAR_PUBLISHED && core->status != CALENDAR_COMPLETED)) return false;
    return core->start_utc > INT64_MIN + ICASH_SYNC_EVENT_LEAD_S && core->start_utc - ICASH_SYNC_EVENT_LEAD_S > now_utc;
}

static icash_sync_wait until_running(const outside_venue_venue *venue, int64_t now_utc) {
    const outside_venue_event *found[ICASH_SYNC_EVENTS_SCAN];
    outside_venue_span span = {.from_utc = now_utc, .to_utc = now_utc};
    icash_sync_wait wait = {.seconds = CLOCKWAKE_DATA_MAX_S, .data_time = true};
    size_t count;
    if (venue == NULL || now_utc >= INT64_MAX - ICASH_SYNC_EVENT_LEAD_S - CLOCKWAKE_DATA_MAX_S - 1) return wait;
    span.to_utc = now_utc + ICASH_SYNC_EVENT_LEAD_S + CLOCKWAKE_DATA_MAX_S + 1;
    count = outside_venue_events_between(venue, &span, found, ICASH_SYNC_EVENTS_SCAN);
    for (size_t index = 0; index < count && index < ICASH_SYNC_EVENTS_SCAN; index++) {
        const calendar_event_set *core = &found[index]->core;
        if (opens_later(core, now_utc)) wait = smaller(wait, data_wait(core->start_utc - ICASH_SYNC_EVENT_LEAD_S, now_utc));
    }
    return wait;
}

static icash_sync_wait pass_wait(const icash_sync_sync *sync, const icash_sync_world *world, int64_t now_utc) {
    icash_sync_wait running = plain(sync->left_s[ICASH_SYNC_COUNT_PASS_RUNNING]);
    icash_sync_wait idle = plain(sync->left_s[ICASH_SYNC_COUNT_PASS_IDLE]);
    if (sync->pass_wanted != 0) return plain(0);
    if (icash_sync_running(sync, world->venue, now_utc)) return running;
    return smaller(idle, larger(running, until_running(world->venue, now_utc)));
}

static icash_sync_wait detail_wait(const icash_sync_sync *sync, int64_t now_utc) {
    icash_sync_wait pause = plain(sync->left_s[ICASH_SYNC_COUNT_PAUSE]);
    int64_t window = sync->detail_window_utc;
    if (sync->queue_len == 0) return plain(no_work);
    if (sync->detail_calls < ICASH_SYNC_DETAIL_BUDGET) return pause;
    window = window > INT64_MAX - ICASH_SYNC_DETAIL_WINDOW_S ? INT64_MAX : window + ICASH_SYNC_DETAIL_WINDOW_S;
    return larger(pause, data_wait(window, now_utc));
}

static bool write_waiting(const icash_sync_sync *sync, const outside_money_money *money) {
    icash_sync_plan pick;
    if (money == NULL) return false;
    return icash_sync_pick_category(sync, money, &pick) || icash_sync_pick_push(sync, money, &pick);
}

static bool listing_open(const icash_sync_sync *sync) {
    return sync->pull_active != 0 || sync->pass_active != 0 || sync->deleted_active != 0 || sync->open_active != 0;
}

static icash_sync_wait work_of(const icash_sync_sync *sync, const icash_sync_world *world, int64_t now_utc) {
    icash_sync_wait work;
    if (listing_open(sync) || write_waiting(sync, world->money)) return plain(0);
    work = detail_wait(sync, now_utc);
    work = smaller(work, left_or_wanted(sync, sync->pull_wanted, ICASH_SYNC_COUNT_PULL));
    work = smaller(work, pass_wait(sync, world, now_utc));
    work = smaller(work, left_or_wanted(sync, sync->deleted_wanted, ICASH_SYNC_COUNT_DELETED));
    return smaller(work, left_or_wanted(sync, sync->open_wanted, ICASH_SYNC_COUNT_OPEN));
}

static icash_sync_wait gate_of(const icash_sync_sync *sync) {
    icash_sync_wait retry = plain(sync->left_s[ICASH_SYNC_COUNT_RETRY]);
    return sync->not_configured != 0 ? larger(retry, plain(sync->left_s[ICASH_SYNC_COUNT_CONFIG])) : retry;
}

static icash_sync_wait need_of(const icash_sync_sync *sync, const icash_sync_world *world, int64_t time_us) {
    icash_sync_wait unknown = {.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    int64_t now_utc = icash_sync_seconds(time_us);
    icash_sync_wait work;
    if (sync == NULL) return plain(no_work);
    if ((sync->fresh & ALL_FRESH) != 0u) return plain(1);
    if (icash_sync_operation_known(sync->operation)) return larger(plain(1), plain(sync->left_s[ICASH_SYNC_COUNT_CALL]));
    if (time_us == INT64_MIN || now_utc <= 0) return unknown;
    work = work_of(sync, world, now_utc);
    if (work.seconds == no_work) return work;
    return larger(plain(1), larger(gate_of(sync), work));
}

clockwake_need icash_sync_need(const icash_sync_sync *sync, const outside_money_money *money,
                               const outside_venue_venue *venue, int64_t time_us) {
    icash_sync_world world = {.money = money, .venue = venue};
    icash_sync_wait wait = need_of(sync, &world, time_us);
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (wait.seconds == no_work) return none;
    return (clockwake_need){.seconds = wait.seconds, .data_time = wait.data_time};
}
