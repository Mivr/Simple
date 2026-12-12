#include "tools/clockcheck/tests/clockkit.h"

#include <string.h>

static const ev_kind_ref kit_inputs[] = {
    {.kind = KIT_SCOPE_A * EV_SCOPE_KINDS, .entry = &clock_tick_entry},
    {.kind = KIT_SCOPE_B * EV_SCOPE_KINDS, .entry = &clock_tick_entry},
};

static const ev_kind_ref kit_outlets[] = {
    {.kind = KIT_SCOPE_A * EV_SCOPE_KINDS + 1, .entry = &clock_wake_entry},
    {.kind = KIT_SCOPE_B * EV_SCOPE_KINDS + 1, .entry = &clock_wake_entry},
};

static const ev_system kit_desk = {
    .name = "desk", .inputs = kit_inputs, .input_count = 2, .outlets = kit_outlets, .outlet_count = 2,
};

static const ev_system kit_quiet = {.name = "quiet"};

static const ev_system *const kit_systems[] = {&kit_desk, &kit_quiet};

const ev_application clockkit_application = {.name = "clockkit", .systems = kit_systems, .system_count = 2};

static clockcheck_work kit_work;

void clockkit_init(clockkit *kit) {
    memset(kit, 0, sizeof *kit);
    kit->base_s = KIT_BASE_S;
}

static clockcheck_event *next(clockkit *kit, clockcheck_class class, uint16_t scope, bool new_group) {
    clockcheck_event *event = &kit->events[kit->count++];
    if (new_group) kit->group++;
    memset(event, 0, sizeof *event);
    event->class = class;
    event->scope = scope;
    event->group = kit->group;
    event->time_us = kit->unknown ? INT64_MIN : (kit->base_s + kit->now_s + kit->skew_s) * 1000000;
    return event;
}

void clockkit_start(clockkit *kit) {
    kit->base_s += kit->now_s;
    kit->now_s = 0;
    memset(kit->last_at, 0, sizeof kit->last_at);
    (void)next(kit, CLOCKCHECK_STARTED, 0, true);
}

void clockkit_at(clockkit *kit, uint32_t second) {
    kit->now_s = second;
}

void clockkit_raw_tick(clockkit *kit, uint16_t scope, clock_tick tick) {
    kit->now_s = tick.at_s;
    next(kit, CLOCKCHECK_TICK, scope, true)->tick = tick;
    kit->last_at[scope] = tick.at_s;
}

void clockkit_tick(clockkit *kit, uint16_t scope, uint32_t at_s, uint32_t asked_s) {
    uint32_t missed = asked_s == 0 ? 0 : at_s - kit->last_at[scope] - 1;
    clockkit_raw_tick(kit, scope, (clock_tick){.missed = missed, .at_s = at_s, .asked_s = asked_s});
}

void clockkit_wake(clockkit *kit, uint16_t scope, uint32_t after_s, uint32_t from_s) {
    next(kit, CLOCKCHECK_WAKE, scope, from_s == 0)->wake = (clock_wake){.after_s = after_s, .from_s = from_s};
}

void clockkit_refusal(clockkit *kit) {
    (void)next(kit, CLOCKCHECK_REFUSAL, 0, true);
}

static bool keep_line(void *context, core_str_t text) {
    clockkit *kit = context;
    size_t length = text.len < CLOCKCHECK_LINE_BYTES - 1 ? text.len : CLOCKCHECK_LINE_BYTES - 1;
    if (kit->line_count >= KIT_LINES) return true;
    memcpy(kit->lines[kit->line_count], text.ptr, length);
    kit->lines[kit->line_count][length] = '\0';
    kit->line_count++;
    return true;
}

clockcheck_rc clockkit_check(clockkit *kit, bool controlled) {
    clockcheck_sink sink = {.context = kit, .line = keep_line};
    if (!clockcheck_begin(&kit_work, &clockkit_application, sink, controlled)) return CLOCKCHECK_ARG;
    for (uint32_t index = 0; index < kit->count; index++) (void)clockcheck_survey(&kit_work, &kit->events[index]);
    clockcheck_rewind(&kit_work);
    for (uint32_t index = 0; index < kit->count; index++) {
        if (!clockcheck_feed(&kit_work, &kit->events[index])) break;
    }
    return clockcheck_end(&kit_work, &kit->report);
}

bool clockkit_said(const clockkit *kit, const char *words) {
    for (uint32_t index = 0; index < kit->line_count; index++) {
        if (strstr(kit->lines[index], words) != NULL) return true;
    }
    return false;
}
