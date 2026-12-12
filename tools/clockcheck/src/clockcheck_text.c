#include <stddef.h>

#include "tools/clockcheck/src/clockcheck_internal.h"

static const char *const rule_names[] = {"none", "L1", "L2", "L3", "L4", "L5", "L6"};

const char *clockcheck_rule_name(clockcheck_rule rule) {
    if (rule < CLOCKCHECK_NO_RULE || rule > CLOCKCHECK_L6) return "unknown";
    return rule_names[rule];
}

static void begin(core_buf_t *text, clockcheck_work *work) {
    (void)core_buf_init(text, work->line, sizeof work->line);
    core_buf_put_str(text, core_str_from_cstr("clockcheck: "));
}

static void put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void put_place(core_buf_t *text, const clockcheck_work *work, const clockcheck_binding *binding) {
    put(text, "process ");
    core_buf_put_u64(text, work->report.processes);
    if (binding == NULL) return;
    put(text, ", system ");
    put(text, work->application->systems[binding->system]->name);
    put(text, ", scope ");
    core_buf_put_u64(text, binding->scope);
}

static bool say(clockcheck_work *work, const core_buf_t *text) {
    if (work->sink.line == NULL || work->sink.line(work->sink.context, core_buf_str(text))) return true;
    work->report.result = CLOCKCHECK_SINK;
    return false;
}

static bool stop(clockcheck_work *work, const clockcheck_binding *binding, clockcheck_rc result, clockcheck_rule rule) {
    work->report.result = result;
    work->report.rule = rule;
    work->report.process = work->report.processes;
    work->report.system = binding == NULL ? CLOCKCHECK_NONE : binding->system;
    work->report.scope = binding == NULL ? CLOCKCHECK_NONE : binding->scope;
    return false;
}

bool clockcheck_fail(clockcheck_work *work, const clockcheck_binding *binding, clockcheck_rule rule, uint64_t group) {
    core_buf_t text;
    begin(&text, work);
    put(&text, clockcheck_rule_name(rule));
    put(&text, " failed: ");
    put_place(&text, work, binding);
    put(&text, ", group ");
    core_buf_put_u64(&text, group);
    (void)say(work, &text);
    work->report.group = group;
    return stop(work, binding, CLOCKCHECK_FAILED, rule);
}

bool clockcheck_skip(clockcheck_work *work, const clockcheck_binding *binding) {
    core_buf_t text;
    work->report.skips++;
    begin(&text, work);
    put(&text, "L3 skipped: ");
    put_place(&text, work, binding);
    put(&text, ": a stamp went back or is unknown");
    if (!say(work, &text)) return false;
    if (!work->controlled) return true;
    return stop(work, binding, CLOCKCHECK_SKIPPED, CLOCKCHECK_L3);
}

bool clockcheck_say_dense(clockcheck_work *work, const clockcheck_binding *binding) {
    core_buf_t text;
    begin(&text, work);
    put_place(&text, work, binding);
    put(&text, ": dense, ");
    core_buf_put_u64(&text, binding->dense_ticks);
    put(&text, " ticks skipped");
    return say(work, &text);
}

static bool say_holds(clockcheck_work *work) {
    core_buf_t text;
    if (work->report.holds == 0) return true;
    begin(&text, work);
    put(&text, "holds ");
    core_buf_put_u64(&text, work->report.holds);
    put(&text, ", the longest ");
    core_buf_put_u64(&text, work->report.hold_most_s);
    put(&text, " s");
    return say(work, &text);
}

bool clockcheck_say_totals(clockcheck_work *work) {
    core_buf_t text;
    if (!say_holds(work)) return false;
    begin(&text, work);
    core_buf_put_u64(&text, work->report.processes);
    put(&text, " processes, ");
    core_buf_put_u64(&text, work->report.ticks);
    put(&text, " ticks, ");
    core_buf_put_u64(&text, work->report.wakes);
    put(&text, " wakes, ");
    core_buf_put_u64(&text, work->report.refusals);
    put(&text, " refusals, ");
    core_buf_put_u64(&text, work->report.skips);
    put(&text, " skipped: ok");
    return say(work, &text);
}
