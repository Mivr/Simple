#include <stddef.h>

#include "tools/clockcheck/src/clockcheck_internal.h"

static bool sound(const clockcheck_binding *binding, const clock_tick *tick) {
    if (tick->at_s <= binding->last_at || tick->asked_s <= binding->last_at || tick->asked_s > tick->at_s) return false;
    return tick->missed == tick->at_s - binding->last_at - 1u;
}

static void note_hold(clockcheck_work *work, const clock_tick *tick) {
    uint32_t held = tick->at_s - tick->asked_s;
    if (held == 0) return;
    work->report.holds++;
    if (held > work->report.hold_most_s) work->report.hold_most_s = held;
}

static bool asked_for(clockcheck_binding *binding, int64_t asked) {
    bool waked = binding->waked && binding->due <= asked + CLOCKCHECK_ASK_SLACK_S;
    if (binding->unsure_open || (binding->soft && asked > binding->soft_due)) binding->skipped = true;
    return waked || binding->refused || binding->unsure_open;
}

static bool answer(clockcheck_work *work, clockcheck_binding *binding, const clockcheck_event *event) {
    int64_t asked = event->tick.asked_s;
    bool wanted = asked_for(binding, asked);
    if (binding->bounded && asked > binding->bound) return clockcheck_fail(work, binding, CLOCKCHECK_L4, event->group);
    if (binding->refused && asked > binding->refused_bound) {
        return clockcheck_fail(work, binding, CLOCKCHECK_L6, event->group);
    }
    if (!wanted) return clockcheck_fail(work, binding, CLOCKCHECK_L5, event->group);
    return true;
}

static void went_in(clockcheck_work *work, clockcheck_binding *binding, const clockcheck_event *event) {
    binding->ticked = true;
    binding->last_at = event->tick.at_s;
    binding->placed = clockcheck_second_of(work, event->time_us, &binding->tick_second);
    binding->waked = false;
    binding->bounded = false;
    binding->soft = false;
    binding->refused = false;
    binding->unsure_open = false;
}

static bool dense_tick(clockcheck_work *work, clockcheck_binding *binding, const clock_tick *tick) {
    binding->dense = true;
    binding->dense_ticks++;
    binding->last_at = tick->at_s;
    work->report.dense_ticks++;
    return true;
}

static bool first_turn(const clockcheck_binding *binding, const clock_tick *tick) {
    return !binding->ticked && tick->asked_s == 0 && tick->missed == tick->at_s;
}

bool clockcheck_tick(clockcheck_work *work, const clockcheck_event *event) {
    clockcheck_binding *binding = clockcheck_binding_of(work, event->system, event->scope);
    if (binding == NULL) return true;
    if (first_turn(binding, &event->tick)) {
        work->report.first_ticks++;
        went_in(work, binding, event);
        return true;
    }
    if (event->tick.asked_s == 0) return dense_tick(work, binding, &event->tick);
    work->report.ticks++;
    if (!sound(binding, &event->tick)) return clockcheck_fail(work, binding, CLOCKCHECK_L1, event->group);
    note_hold(work, &event->tick);
    if (!answer(work, binding, event)) return false;
    went_in(work, binding, event);
    return true;
}

static int64_t least(bool set, int64_t held, int64_t value) {
    return set && held <= value ? held : value;
}

static void note_due(clockcheck_binding *binding, int64_t due, int64_t bound) {
    binding->due = least(binding->waked, binding->due, due);
    binding->bound = least(binding->bounded, binding->bound, bound);
    binding->waked = true;
    binding->bounded = true;
}

static bool tick_wake(clockcheck_work *work, clockcheck_binding *binding, const clockcheck_event *event) {
    int64_t due = (int64_t)event->wake.from_s + clockcheck_least_one(event->wake.after_s);
    int64_t next = binding->tick_second + CLOCKCHECK_ASK_SLACK_S;
    if (!binding->ticked || event->wake.from_s != binding->last_at) {
        return clockcheck_fail(work, binding, CLOCKCHECK_L2, event->group);
    }
    if (binding->placed) {
        note_due(binding, due, due > next ? due : next);
        return true;
    }
    binding->due = least(binding->waked, binding->due, due);
    binding->soft_due = least(binding->soft, binding->soft_due, due);
    binding->waked = true;
    binding->soft = true;
    return true;
}

bool clockcheck_wake(clockcheck_work *work, const clockcheck_event *event) {
    clockcheck_binding *binding = clockcheck_binding_of(work, event->system, event->scope);
    int64_t second;
    if (binding == NULL) return true;
    work->report.wakes++;
    if (binding->dense) return true;
    if (event->wake.from_s != 0) return tick_wake(work, binding, event);
    if (!clockcheck_second_of(work, event->time_us, &second)) {
        binding->unsure_open = true;
        return true;
    }
    second += clockcheck_least_one(event->wake.after_s);
    note_due(binding, second, second);
    return true;
}

bool clockcheck_refusal(clockcheck_work *work, const clockcheck_event *event) {
    int64_t second = 0;
    bool placed = clockcheck_second_of(work, event->time_us, &second);
    work->report.refusals++;
    for (uint16_t index = 0; index < work->binding_count; index++) {
        clockcheck_binding *binding = &work->bindings[index];
        if (binding->system != event->system) continue;
        binding->unsure_open = binding->unsure_open || !placed;
        if (!placed) continue;
        binding->refused_bound = least(binding->refused, binding->refused_bound, second + CLOCKCHECK_REFUSAL_SLACK_S);
        binding->refused = true;
    }
    return true;
}
