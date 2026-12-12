#ifndef TOOLS_CLOCKCHECK_TESTS_CLOCKKIT_H
#define TOOLS_CLOCKCHECK_TESTS_CLOCKKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/clockcheck/clockcheck.h"

enum {
    KIT_SCOPE_A = 3,
    KIT_SCOPE_B = 4,
    KIT_EVENTS = 64,
    KIT_LINES = 16,
    KIT_BASE_S = 100
};

typedef struct clockkit {
    clockcheck_event events[KIT_EVENTS];
    uint32_t count;
    uint64_t group;
    int64_t base_s;
    uint32_t now_s;
    int64_t skew_s;
    bool unknown;
    uint32_t last_at[KIT_SCOPE_B + 1];
    char lines[KIT_LINES][CLOCKCHECK_LINE_BYTES];
    uint32_t line_count;
    clockcheck_report report;
} clockkit;

extern const ev_application clockkit_application;

void clockkit_init(clockkit *kit);
void clockkit_start(clockkit *kit);
void clockkit_at(clockkit *kit, uint32_t second);
void clockkit_raw_tick(clockkit *kit, uint16_t scope, clock_tick tick);
void clockkit_tick(clockkit *kit, uint16_t scope, uint32_t at_s, uint32_t asked_s);
void clockkit_wake(clockkit *kit, uint16_t scope, uint32_t after_s, uint32_t from_s);
void clockkit_refusal(clockkit *kit);
clockcheck_rc clockkit_check(clockkit *kit, bool controlled);
bool clockkit_said(const clockkit *kit, const char *words);

#endif
