#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { ALL_FRESH = (1u << (VIVA_SYNC_COUNTS + 1)) - 1u, CALENDAR_PUBLISHED = 1, CALENDAR_COMPLETED = 2 };

typedef struct viva_sync_wait {
    uint32_t seconds;
    bool data_time;
} viva_sync_wait;

static viva_sync_wait plain(uint32_t seconds) {
    return (viva_sync_wait){.seconds = seconds, .data_time = false};
}

static viva_sync_wait larger(viva_sync_wait first, viva_sync_wait second) {
    if (first.seconds != second.seconds) return first.seconds > second.seconds ? first : second;
    return (viva_sync_wait){.seconds = first.seconds, .data_time = first.data_time && second.data_time};
}

static viva_sync_wait smaller(viva_sync_wait first, viva_sync_wait second) {
    if (first.seconds != second.seconds) return first.seconds < second.seconds ? first : second;
    return (viva_sync_wait){.seconds = first.seconds, .data_time = first.data_time && second.data_time};
}

static viva_sync_wait data_wait(int64_t until_utc, int64_t now_utc) {
    viva_sync_wait wait = {.seconds = 0, .data_time = true};
    if (until_utc <= now_utc) return wait;
    wait.seconds = until_utc - now_utc >= VIVA_SYNC_DATA_WAIT_MAX_S ? VIVA_SYNC_DATA_WAIT_MAX_S
                                                                      : (uint32_t)(until_utc - now_utc);
    return wait;
}

static viva_sync_wait left_or_wanted(const viva_sync_sync *sync, uint8_t wanted, uint32_t count) {
    return plain(wanted != 0 ? 0u : sync->left_s[count]);
}

static viva_sync_wait until_running(const viva_sync_world *reads) {
    const outside_venue_event *found[VIVA_SYNC_EVENTS_SCAN];
    outside_venue_span span = {.from_utc = reads->now_utc, .to_utc = reads->now_utc};
    viva_sync_wait wait = {.seconds = VIVA_SYNC_DATA_WAIT_MAX_S, .data_time = true};
    size_t count;
    if (reads->venue == NULL || reads->now_utc >= INT64_MAX - 2 * VIVA_SYNC_DATA_WAIT_MAX_S) return wait;
    span.to_utc = reads->now_utc + VIVA_SYNC_EVENT_LEAD_S + VIVA_SYNC_DATA_WAIT_MAX_S + 1;
    count = outside_venue_events_between(reads->venue, &span, found, VIVA_SYNC_EVENTS_SCAN);
    for (size_t index = 0; index < count && index < VIVA_SYNC_EVENTS_SCAN; index++) {
        const calendar_event_set *core = &found[index]->core;
        if (core->brand == 0 || (core->status != CALENDAR_PUBLISHED && core->status != CALENDAR_COMPLETED)) continue;
        if (core->start_utc <= INT64_MIN + VIVA_SYNC_EVENT_LEAD_S) continue;
        if (core->start_utc - VIVA_SYNC_EVENT_LEAD_S <= reads->now_utc) continue;
        wait = smaller(wait, data_wait(core->start_utc - VIVA_SYNC_EVENT_LEAD_S, reads->now_utc));
    }
    return wait;
}

static viva_sync_wait pass_period(const viva_sync_sync *sync, const viva_sync_world *reads) {
    viva_sync_wait running = plain(sync->left_s[VIVA_SYNC_COUNT_PASS_RUNNING]);
    viva_sync_wait idle = plain(sync->left_s[VIVA_SYNC_COUNT_PASS_IDLE]);
    if (viva_sync_running(reads, reads->now_utc)) return smaller(running, idle);
    return smaller(idle, larger(running, until_running(reads)));
}

static viva_sync_wait pass_work(const viva_sync_sync *sync, const viva_sync_world *reads, int64_t mark) {
    int64_t now = reads->now_utc;
    viva_sync_wait possible;
    viva_sync_wait due;
    if (mark <= 0) return left_or_wanted(sync, sync->pass_wanted, VIVA_SYNC_COUNT_PASS_IDLE);
    possible = now > mark ? plain(0) : data_wait(viva_sync_plus(mark, 1), now);
    due = sync->pass_wanted != 0 ? plain(0)
                                 : smaller(data_wait(viva_sync_settled_at(mark), now), pass_period(sync, reads));
    return larger(possible, due);
}

static viva_sync_wait account_work(const viva_sync_sync *sync) {
    viva_sync_wait off = plain(sync->account_off != 0 ? sync->left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF] : 0u);
    return larger(off, left_or_wanted(sync, sync->account_wanted, VIVA_SYNC_COUNT_ACCOUNT));
}

static viva_sync_wait work_of(const viva_sync_sync *sync, const viva_sync_world *reads) {
    viva_sync_wait work;
    if (sync->pass_active != 0 && sync->pass_cursor_utc < sync->pass_to_utc) return plain(0);
    if (sync->account_active != 0 && sync->account_off == 0 && sync->account_keys != 0) return plain(0);
    work = left_or_wanted(sync, sync->wallets_wanted, VIVA_SYNC_COUNT_WALLETS);
    work = smaller(work, left_or_wanted(sync, sync->beneficiaries_wanted, VIVA_SYNC_COUNT_BENEFICIARIES));
    work = smaller(work, pass_work(sync, reads, outside_money_card_taken_up_to(reads->money)));
    return sync->account_keys != 0 ? smaller(work, account_work(sync)) : work;
}

static viva_sync_wait gate_of(const viva_sync_sync *sync) {
    viva_sync_wait gate = larger(plain(sync->left_s[VIVA_SYNC_COUNT_SPACING]), plain(sync->left_s[VIVA_SYNC_COUNT_RETRY]));
    return sync->not_configured != 0 ? larger(gate, plain(sync->left_s[VIVA_SYNC_COUNT_CONFIG])) : gate;
}

static viva_sync_wait need_of(const viva_sync_sync *sync, const viva_sync_world *reads, bool time_known) {
    viva_sync_wait unknown = {.seconds = VIVA_SYNC_UNKNOWN_TIME_WAIT_S, .data_time = true};
    if (sync == NULL || reads == NULL || reads->money == NULL) return plain(VIVA_SYNC_NEED_NONE);
    if ((sync->fresh & ALL_FRESH) != 0u) return plain(1);
    if (viva_sync_operation_known(sync->operation)) return larger(plain(1), plain(sync->left_s[VIVA_SYNC_COUNT_CALL]));
    if (!time_known || reads->now_utc <= 0) return unknown;
    if (viva_sync_asked_full(sync)) return plain(VIVA_SYNC_NEED_NONE);
    return larger(plain(1), larger(gate_of(sync), work_of(sync, reads)));
}

uint32_t viva_sync_need_s(const viva_sync_sync *sync, const viva_sync_world *reads, bool time_known) {
    return need_of(sync, reads, time_known).seconds;
}

clockwake_need viva_sync_need(const viva_sync_sync *sync, const outside_money_money *money, const outside_venue_venue *venue,
                              int64_t time_us) {
    viva_sync_world world = {.money = money, .venue = venue, .now_utc = viva_sync_seconds(time_us)};
    viva_sync_wait wait = need_of(sync, &world, time_us != INT64_MIN);
    return (clockwake_need){.seconds = wait.seconds, .data_time = wait.data_time && wait.seconds != 0};
}
