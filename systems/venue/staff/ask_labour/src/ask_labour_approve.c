#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

static const char *const ask_labour_approve_names[] = {"month"};

static const args_keys ask_labour_approve_keys = {.names = ask_labour_approve_names, .count = 1,
                                                  .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                                  .after = "."};

static const char ask_labour_changed[] = "Not approved: the shifts changed while approving; call again.";
static const char ask_labour_full[] = "Refused: the schedule store is full (240 approvals, 8192 rows); nothing approved.";

enum { ASK_LABOUR_RULE_BITS = 32 };

_Static_assert(CONTRACTS_APPROVALS_CAP == 240 && CONTRACTS_ROWS_CAP == 8192, "the full text says 240 and 8192");

typedef struct ask_labour_breaks {
    uint32_t kept;
    uint32_t rules;
} ask_labour_breaks;

static ask_labour_breaks ask_labour_blocking(const contracts_finding *items, size_t count) {
    ask_labour_breaks breaks = {0, 0};
    uint32_t seen = 0;
    for (size_t index = 0; index < count; index++) {
        if (!contracts_blocking(items[index].rule) || items[index].rule >= ASK_LABOUR_RULE_BITS) continue;
        seen |= 1u << items[index].rule;
        breaks.kept++;
    }
    for (uint32_t bit = 0; bit < ASK_LABOUR_RULE_BITS; bit++) breaks.rules += (seen >> bit) & 1u;
    return breaks;
}

static bool ask_labour_rule_refusal(const ask_labour_run *run, const contracts_world *world, int32_t month) {
    contracts_finding *items = core_arena_alloc(run->arena, sizeof(contracts_finding) * ASK_LABOUR_FINDINGS_CAP,
                                                _Alignof(contracts_finding));
    contracts_found found = {.items = items, .cap = ASK_LABOUR_FINDINGS_CAP};
    contracts_range range = {.from_day = month, .to_day = eutime_month_next(month) - 1};
    staff_answered_records answered = {.outcome = STAFF_OUTCOME_REFUSED, .month_day = month};
    ask_labour_breaks breaks;
    if (items == NULL) {
        ask_labour_broken(run);
        return true;
    }
    breaks = ask_labour_blocking(items, contracts_findings(world, &range, &found));
    if (breaks.kept == 0u) return false;
    answered.shifts = breaks.kept;
    answered.minutes = breaks.rules;
    ask_labour_records(run, &answered);
    return true;
}

static void ask_labour_no_planned(const ask_labour_run *run, int32_t month) {
    core_buf_t *text = ask_labour_failure(run);
    if (text == NULL) return;
    ask_labour_put(text, "Refused: ");
    ask_labour_put_month(text, month);
    ask_labour_put(text, " has no planned shift of a declared person; nothing approved.");
}

static bool ask_labour_rows_ready(const ask_labour_run *run, ask_labour_rows *rows) {
    rows->rows = core_arena_alloc(run->arena, sizeof(staff_schedule_row) * ASK_LABOUR_ROWS_CAP,
                                  _Alignof(staff_schedule_row));
    rows->view = core_arena_alloc(run->arena, sizeof(shifts_shift) * SHIFTS_PER_EVENT, _Alignof(shifts_shift));
    return rows->rows != NULL && rows->view != NULL;
}

static void ask_labour_send_approve(const ask_labour_run *run, int32_t month, const contracts_print *print,
                                    const ask_labour_rows *rows) {
    int32_t today = eutime_local_day(run->now_s, CONTRACTS_UTC_OFFSET_S);
    staff_approve request = {.call = *run->call, .hash = print->hash, .month_day = month, .shifts = print->shifts,
                             .minutes = print->minutes, .row_count = (uint16_t)rows->count,
                             .late = today >= month ? 1u : 0u};
    uint32_t bytes = rows->count * (uint32_t)sizeof(staff_schedule_row);
    unsigned char *tail = ask_labour_emit_staff_contracts_approve(run->out, &request, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) memcpy(tail, rows->rows, bytes);
    ev_commit(run->out);
}

static void ask_labour_approve_month(const ask_labour_run *run, int32_t month) {
    contracts_world world = {.book = run->book, .reader = &run->state};
    contracts_print print = {.shifts = 0};
    ask_labour_rows rows = {.count = 0};
    if (ask_labour_rule_refusal(run, &world, month)) return;
    if (!contracts_fingerprint(&world, month, &print) || !ask_labour_rows_ready(run, &rows)) {
        ask_labour_broken(run);
        return;
    }
    if (print.shifts == 0u) ask_labour_no_planned(run, month);
    if (!args_failing(run->reader)) ask_labour_collect_rows(run, month, &rows);
    if (rows.full) {
        args_fail(run->reader, ask_labour_full);
    } else if (rows.count != print.shifts) {
        args_fail(run->reader, ask_labour_changed);
    }
    if (ask_labour_refused(run)) return;
    ask_labour_send_approve(run, month, &print, &rows);
}

void ask_labour_approve_schedule(const ask_labour_run *run) {
    int32_t month = 0;
    if (!ask_labour_begin(run, &ask_labour_approve_keys)) return;
    (void)ask_labour_month(run, "month", true, &month);
    if (ask_labour_refused(run)) return;
    ask_labour_approve_month(run, month);
}
