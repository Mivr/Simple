#include <stddef.h>

#include "tools/clockcheck/src/clockcheck_internal.h"

bool clockcheck_known(int64_t time_us) {
    return time_us >= 0;
}

int64_t clockcheck_seconds(int64_t time_us) {
    return time_us / CLOCKCHECK_US_PER_S;
}

int64_t clockcheck_least_one(uint32_t seconds) {
    return seconds > CLOCKCHECK_ASK_SLACK_S ? (int64_t)seconds : CLOCKCHECK_ASK_SLACK_S;
}

bool clockcheck_second_of(const clockcheck_work *work, int64_t time_us, int64_t *second) {
    int64_t placed;
    if (!work->place.sure || !clockcheck_known(time_us)) return false;
    placed = clockcheck_seconds(time_us) - work->place.offset;
    *second = placed > 0 ? placed : 0;
    return true;
}

static void stamp(clockcheck_work *work, int64_t time_us) {
    if (!clockcheck_known(time_us)) return;
    if (work->stamped && time_us < work->last_us) work->unsure = true;
    if (!work->stamped || time_us > work->last_us) work->last_us = time_us;
    work->stamped = true;
}

static bool started(clockcheck_work *work, uint64_t group) {
    if (work->in_process && group == work->start_group) return true;
    if (work->in_process && !clockcheck_close_process(work, false)) return false;
    clockcheck_open_process(work, group);
    return true;
}

bool clockcheck_enter(clockcheck_work *work, const clockcheck_event *event) {
    if (event->class == CLOCKCHECK_STARTED && !started(work, event->group)) return false;
    if (!work->in_process) clockcheck_open_process(work, event->group);
    stamp(work, event->time_us);
    return true;
}

bool clockcheck_survey(clockcheck_work *work, const clockcheck_event *event) {
    int64_t offset;
    if (work == NULL || event == NULL || work->application == NULL || !work->surveying) return false;
    (void)clockcheck_enter(work, event);
    if (event->class != CLOCKCHECK_TICK || event->tick.asked_s == 0 || !clockcheck_known(event->time_us)) return true;
    offset = clockcheck_seconds(event->time_us) - event->tick.at_s;
    if (!work->place.placed || offset < work->place.offset) work->place.offset = offset;
    work->place.placed = true;
    return true;
}

void clockcheck_rewind(clockcheck_work *work) {
    if (work == NULL || !work->surveying) return;
    if (work->in_process) (void)clockcheck_close_process(work, true);
    work->surveying = false;
    work->in_process = false;
    work->report = (clockcheck_report){.result = CLOCKCHECK_OK};
}

static bool short_payload(clockcheck_work *work, const clockcheck_event *event) {
    const clockcheck_binding *binding = clockcheck_binding_of(work, event->system, event->scope);
    return clockcheck_fail(work, binding, CLOCKCHECK_L1, event->group);
}

static bool feeding(const clockcheck_work *work, const clockcheck_event *event) {
    if (work == NULL || event == NULL || work->application == NULL) return false;
    return work->report.result == CLOCKCHECK_OK && !work->surveying;
}

bool clockcheck_feed(clockcheck_work *work, const clockcheck_event *event) {
    if (!feeding(work, event) || !clockcheck_enter(work, event)) return false;
    switch (event->class) {
        case CLOCKCHECK_TICK: return clockcheck_tick(work, event);
        case CLOCKCHECK_WAKE: return clockcheck_wake(work, event);
        case CLOCKCHECK_REFUSAL: return clockcheck_refusal(work, event);
        case CLOCKCHECK_SHORT: return short_payload(work, event);
        default: return true;
    }
}
