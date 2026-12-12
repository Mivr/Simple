#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { ALL_FRESH = (1u << (VIVA_SYNC_COUNTS + 1)) - 1u, CALENDAR_PUBLISHED = 1, CALENDAR_COMPLETED = 2 };

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t smaller(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static uint32_t data_wait(int64_t until_utc, int64_t now_utc) {
    if (until_utc <= now_utc) return 0;
    if (until_utc - now_utc >= VIVA_SYNC_DATA_WAIT_MAX_S) return VIVA_SYNC_DATA_WAIT_MAX_S;
    return (uint32_t)(until_utc - now_utc);
}

static uint32_t left_or_wanted(const viva_sync_sync *sync, uint8_t wanted, uint32_t count) {
    return wanted != 0 ? 0u : sync->left_s[count];
}

static uint32_t until_running(const viva_sync_world *reads) {
    const outside_venue_event *found[VIVA_SYNC_EVENTS_SCAN];
    outside_venue_span span = {.from_utc = reads->now_utc, .to_utc = reads->now_utc};
    uint32_t wait = VIVA_SYNC_DATA_WAIT_MAX_S;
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

static uint32_t pass_period(const viva_sync_sync *sync, const viva_sync_world *reads) {
    uint32_t running = sync->left_s[VIVA_SYNC_COUNT_PASS_RUNNING];
    uint32_t idle = sync->left_s[VIVA_SYNC_COUNT_PASS_IDLE];
    if (viva_sync_running(reads, reads->now_utc)) return smaller(running, idle);
    return smaller(idle, larger(running, until_running(reads)));
}

static uint32_t pass_work(const viva_sync_sync *sync, const viva_sync_world *reads, int64_t mark) {
    int64_t now = reads->now_utc;
    uint32_t possible;
    uint32_t due;
    if (mark <= 0) return left_or_wanted(sync, sync->pass_wanted, VIVA_SYNC_COUNT_PASS_IDLE);
    possible = now > mark ? 0u : data_wait(viva_sync_plus(mark, 1), now);
    due = sync->pass_wanted != 0 ? 0u : smaller(data_wait(viva_sync_settled_at(mark), now), pass_period(sync, reads));
    return larger(possible, due);
}

static uint32_t account_work(const viva_sync_sync *sync) {
    uint32_t off = sync->account_off != 0 ? sync->left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF] : 0u;
    return larger(off, left_or_wanted(sync, sync->account_wanted, VIVA_SYNC_COUNT_ACCOUNT));
}

static uint32_t work_s(const viva_sync_sync *sync, const viva_sync_world *reads) {
    uint32_t work;
    if (sync->pass_active != 0 && sync->pass_cursor_utc < sync->pass_to_utc) return 0;
    if (sync->account_active != 0 && sync->account_off == 0) return 0;
    work = left_or_wanted(sync, sync->wallets_wanted, VIVA_SYNC_COUNT_WALLETS);
    work = smaller(work, left_or_wanted(sync, sync->beneficiaries_wanted, VIVA_SYNC_COUNT_BENEFICIARIES));
    work = smaller(work, pass_work(sync, reads, outside_money_card_taken_up_to(reads->money)));
    return smaller(work, account_work(sync));
}

static uint32_t gate_s(const viva_sync_sync *sync) {
    uint32_t gate = larger(sync->left_s[VIVA_SYNC_COUNT_SPACING], sync->left_s[VIVA_SYNC_COUNT_RETRY]);
    return sync->not_configured != 0 ? larger(gate, sync->left_s[VIVA_SYNC_COUNT_CONFIG]) : gate;
}

uint32_t viva_sync_need_s(const viva_sync_sync *sync, const viva_sync_world *reads, bool time_known) {
    if (sync == NULL || reads == NULL || reads->money == NULL) return VIVA_SYNC_NEED_NONE;
    if ((sync->fresh & ALL_FRESH) != 0u) return 1;
    if (viva_sync_operation_known(sync->operation)) return larger(1u, sync->left_s[VIVA_SYNC_COUNT_CALL]);
    if (!time_known || reads->now_utc <= 0) return VIVA_SYNC_UNKNOWN_TIME_WAIT_S;
    if (viva_sync_asked_full(sync)) return VIVA_SYNC_NEED_NONE;
    return larger(1u, larger(gate_s(sync), work_s(sync, reads)));
}
