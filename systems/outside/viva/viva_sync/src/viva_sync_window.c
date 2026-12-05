#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { CALENDAR_PUBLISHED = 1, CALENDAR_COMPLETED = 2 };

static bool event_started(const calendar_event_set *core, int64_t now_utc) {
    if (core->start_utc < INT64_MIN + VIVA_SYNC_EVENT_LEAD_S) return true;
    return now_utc >= core->start_utc - VIVA_SYNC_EVENT_LEAD_S;
}

static bool event_not_over(const calendar_event_set *core, int64_t now_utc) {
    if (core->end_utc > INT64_MAX - VIVA_SYNC_EVENT_TAIL_S) return true;
    return now_utc < core->end_utc + VIVA_SYNC_EVENT_TAIL_S;
}

static bool event_open(const calendar_event_set *core, int64_t now_utc) {
    if (core->brand == 0) return false;
    if (core->status != CALENDAR_PUBLISHED && core->status != CALENDAR_COMPLETED) return false;
    return event_started(core, now_utc) && event_not_over(core, now_utc);
}

static bool calendar_open(const outside_venue_venue *venue, int64_t now_utc) {
    const outside_venue_event *found[VIVA_SYNC_EVENTS_SCAN];
    outside_venue_span span;
    size_t count;
    if (now_utc >= INT64_MAX - VIVA_SYNC_EVENT_LEAD_S - 1) return false;
    span.from_utc = now_utc - VIVA_SYNC_EVENT_TAIL_S;
    span.to_utc = now_utc + VIVA_SYNC_EVENT_LEAD_S + 1;
    count = outside_venue_events_between(venue, &span, found, VIVA_SYNC_EVENTS_SCAN);
    for (size_t index = 0; index < count && index < VIVA_SYNC_EVENTS_SCAN; index++) {
        if (event_open(&found[index]->core, now_utc)) return true;
    }
    return false;
}

static bool selling_lately(const outside_money_money *money, int64_t now_utc) {
    int64_t newest = outside_money_card_newest_utc(money);
    return newest > 0 && newest <= INT64_MAX - VIVA_SYNC_ACTIVE_S && now_utc < newest + VIVA_SYNC_ACTIVE_S;
}

bool viva_sync_running(const viva_sync_world *world, int64_t now_utc) {
    if (world == NULL || now_utc <= 0) return false;
    if (world->money != NULL && selling_lately(world->money, now_utc)) return true;
    return world->venue != NULL && calendar_open(world->venue, now_utc);
}

int64_t viva_sync_pass_mark(int64_t pass_to_utc, int64_t pass_started_utc) {
    int64_t settled;
    if (pass_to_utc <= 0 || pass_started_utc <= 0) return 0;
    settled = pass_started_utc - VIVA_SYNC_SETTLE_S;
    if (pass_to_utc < settled) settled = pass_to_utc;
    if (settled <= 0) return 0;
    return eutime_night_start_utc(eutime_night(settled, VIVA_SYNC_UTC_OFFSET_S), VIVA_SYNC_UTC_OFFSET_S);
}

int64_t viva_sync_settled_at(int64_t mark) {
    int32_t night = eutime_night(mark, VIVA_SYNC_UTC_OFFSET_S);
    return viva_sync_plus(eutime_night_start_utc(night + 1, VIVA_SYNC_UTC_OFFSET_S), VIVA_SYNC_SETTLE_S);
}

int64_t viva_sync_pass_end(const viva_sync_view *look) {
    int32_t night = eutime_night(look->mark, VIVA_SYNC_UTC_OFFSET_S);
    int64_t limit = eutime_night_start_utc(night + VIVA_SYNC_PASS_NIGHTS_MAX, VIVA_SYNC_UTC_OFFSET_S);
    return look->clock->now_utc < limit ? look->clock->now_utc : limit;
}

bool viva_sync_pass_due(const viva_sync_view *look, bool *possible) {
    const viva_sync_sync *sync = look->sync;
    uint32_t count = VIVA_SYNC_COUNT_PASS_IDLE;
    *possible = viva_sync_pass_end(look) > look->mark;
    if (sync->pass_wanted != 0 || viva_sync_settled_at(look->mark) <= look->clock->now_utc) return true;
    if (viva_sync_running(look->world, look->clock->now_utc)) count = VIVA_SYNC_COUNT_PASS_RUNNING;
    return viva_sync_count_over(sync, count, look->clock->step_s);
}

int64_t viva_sync_account_start(const outside_money_money *money) {
    int64_t newest = outside_money_wallet_newest_txn_utc(money);
    return newest > VIVA_SYNC_ACCOUNT_OVERLAP_S ? newest - VIVA_SYNC_ACCOUNT_OVERLAP_S : 0;
}

bool viva_sync_token_due(const viva_sync_sync *sync, uint32_t step_s) {
    return viva_sync_left_after(sync, VIVA_SYNC_COUNT_TOKEN, step_s) <= VIVA_SYNC_TOKEN_MARGIN_S;
}
