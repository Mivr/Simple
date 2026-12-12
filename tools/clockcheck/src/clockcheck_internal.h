#ifndef TOOLS_CLOCKCHECK_SRC_CLOCKCHECK_INTERNAL_H
#define TOOLS_CLOCKCHECK_SRC_CLOCKCHECK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "tools/clockcheck/clockcheck.h"

enum { CLOCKCHECK_ASK_SLACK_S = 1, CLOCKCHECK_REFUSAL_SLACK_S = 2, CLOCKCHECK_US_PER_S = 1000000 };

clockcheck_binding *clockcheck_binding_of(clockcheck_work *work, uint16_t system, uint16_t scope);
bool clockcheck_known(int64_t time_us);
int64_t clockcheck_seconds(int64_t time_us);
int64_t clockcheck_least_one(uint32_t seconds);
bool clockcheck_second_of(const clockcheck_work *work, int64_t time_us, int64_t *second);
bool clockcheck_enter(clockcheck_work *work, const clockcheck_event *event);
bool clockcheck_tick(clockcheck_work *work, const clockcheck_event *event);
bool clockcheck_wake(clockcheck_work *work, const clockcheck_event *event);
bool clockcheck_refusal(clockcheck_work *work, const clockcheck_event *event);
void clockcheck_open_process(clockcheck_work *work, uint64_t group);
bool clockcheck_close_process(clockcheck_work *work, bool at_end);
bool clockcheck_fail(clockcheck_work *work, const clockcheck_binding *binding, clockcheck_rule rule, uint64_t group);
bool clockcheck_skip(clockcheck_work *work, const clockcheck_binding *binding);
bool clockcheck_say_dense(clockcheck_work *work, const clockcheck_binding *binding);
bool clockcheck_say_totals(clockcheck_work *work);

#endif
