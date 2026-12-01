#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_report.h"

static const char *const approve_names[] = {"month"};

static const char k_changed[] = "Not approved: the shifts changed while approving; call again.";

typedef struct {
    labourtool_run_t *run;
    int32_t month;
    size_t n_rows;
} approve_t;

static bool blocking(uint8_t rule) {
    return (rule >= CONTRACTS_RULE_SHIFT_TOO_LONG && rule <= CONTRACTS_RULE_ABOVE_NORM) ||
           (rule >= CONTRACTS_RULE_OUTSIDE_CONTRACT && rule <= CONTRACTS_RULE_NOT_REGISTERED);
}

static size_t blocking_findings(const approve_t *approve, uint32_t *rules_broken) {
    const labourtool_run_t *run = approve->run;
    contracts_finding_t *findings = run->ctx->findings;
    size_t matched = 0, kept = 0, index;
    size_t written = contracts_findings(run->contracts, run->shifts, run->cal, run->people, approve->month,
                                        eutime_month_next(approve->month) - 1, findings, LABOURTOOL_FINDINGS_MAX,
                                        &matched);
    uint32_t seen = 0;
    for (index = 0; index < written; index++) {
        if (!blocking(findings[index].rule)) continue;
        seen |= 1u << findings[index].rule;
        findings[kept++] = findings[index];
    }
    *rules_broken = 0;
    for (index = 0; index < LABOURTOOL_RULES; index++) *rules_broken += (seen >> index) & 1u;
    return kept;
}

static bool refuse_findings(const approve_t *approve, size_t count, uint32_t rules_broken, core_buf_t *text) {
    const contracts_finding_t *findings = approve->run->ctx->findings;
    size_t index;
    labourtool_put(text, "Refused: the schedule of ");
    labourtool_put_month(text, approve->month);
    labourtool_put(text, " breaks ");
    labourtool_put_count(text, rules_broken, "rule", "rules");
    labourtool_put_line(text, "; nothing approved.");
    for (index = 0; index < count; index++) {
        labourtool_put(text, "- ");
        labourtool_put(text, labourtool_rule_word(findings[index].rule));
        core_buf_put_char(text, ' ');
        labourtool_put_person(text, approve->run, findings[index].person);
        core_buf_put_char(text, ' ');
        labourtool_put_finding_when(text, approve->run, &findings[index]);
        core_buf_put_char(text, '\n');
    }
    return false;
}

static bool row_before(const contracts_row_t *left, const contracts_row_t *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->person != right->person) return left->person < right->person;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return left->event_first < right->event_first;
}

static void insert_row(approve_t *approve, const labourtool_shift_t *shift) {
    contracts_row_t *rows = approve->run->ctx->rows;
    contracts_row_t row;
    size_t place = approve->n_rows;
    memset(&row, 0, sizeof row);
    row.start_utc = shift->start_utc;
    row.end_utc = shift->end_utc;
    row.person = shift->person;
    row.position = shift->position;
    row.slot = shift->slot;
    row.event_first = shift->event_first;
    while (place > 0 && row_before(&row, &rows[place - 1u])) {
        rows[place] = rows[place - 1u];
        place--;
    }
    rows[place] = row;
    approve->n_rows++;
}

static bool take_person(approve_t *approve, uint32_t person) {
    const labourtool_run_t *run = approve->run;
    int32_t next_month = eutime_month_next(approve->month);
    int64_t from_utc = labourtool_night_start(approve->month - 1), to_utc = labourtool_night_start(next_month + 1);
    labourtool_shift_t shifts[2];
    int current = 0;
    bool more = labourtool_next_shift(run, person, NULL, from_utc, to_utc, &shifts[0]);
    while (more) {
        const labourtool_shift_t *shift = &shifts[current];
        if (shift->night >= approve->month && shift->night < next_month &&
            contracts_declared(run->contracts, person, shift->night)) {
            if (approve->n_rows >= CONTRACTS_STAGING_CAP) return false;
            insert_row(approve, shift);
        }
        more = labourtool_next_shift(run, person, shift, from_utc, to_utc, &shifts[1 - current]);
        current = 1 - current;
    }
    return true;
}

static bool collect_rows(approve_t *approve) {
    uint32_t person = labourtool_next_person(approve->run->shifts, 0);
    approve->n_rows = 0;
    while (person != 0) {
        if (!take_person(approve, person)) return false;
        person = labourtool_next_person(approve->run->shifts, person);
    }
    return true;
}

static bool refused(const labourtool_result_t *result, core_buf_t *text) {
    if (result->outcome == LABOURTOOL_REFUSED && result->reason == CONTRACTS_REJECT_STAGING) {
        return labourtool_fail(text, k_changed);
    }
    if (result->outcome == LABOURTOOL_REFUSED) {
        return labourtool_refuse(text, LABOURTOOL_OBJECT_SCHEDULE, result->reason, "approved");
    }
    return labourtool_not_recorded(text, "approved");
}

static bool stage(approve_t *approve, core_buf_t *text) {
    contracts_planned_t planned;
    labourtool_result_t result;
    size_t index;
    for (index = 0; index < approve->n_rows; index += CONTRACTS_PLANNED_ROWS) {
        size_t count = approve->n_rows - index < CONTRACTS_PLANNED_ROWS ? approve->n_rows - index
                                                                        : CONTRACTS_PLANNED_ROWS;
        memset(&planned, 0, sizeof planned);
        planned.month_day = approve->month;
        planned.index = (uint16_t)index;
        planned.count = (uint8_t)count;
        memcpy(planned.rows, &approve->run->ctx->rows[index], count * sizeof planned.rows[0]);
        result = labourtool_submit(approve->run->ctx, CONTRACTS_PUT_PLANNED, &planned, sizeof planned,
                                   CONTRACTS_PLANNED_SET);
        if (result.outcome != LABOURTOOL_ANSWERED) return refused(&result, text);
    }
    return true;
}

static bool decide(approve_t *approve, core_buf_t *text) {
    const contracts_fingerprint_t *fingerprint = &approve->run->ctx->fingerprint;
    contracts_approval_t approval;
    labourtool_result_t result;
    memset(&approval, 0, sizeof approval);
    approval.month_day = approve->month;
    approval.person = approve->run->caller;
    approval.decided_utc = approve->run->now_utc;
    approval.shifts = fingerprint->shifts;
    approval.minutes = fingerprint->minutes;
    approval.hash = fingerprint->hash;
    approval.late = approve->run->today >= approve->month ? 1u : 0u;
    result = labourtool_submit(approve->run->ctx, CONTRACTS_APPROVE, &approval, sizeof approval, CONTRACTS_APPROVED);
    if (result.outcome != LABOURTOOL_ANSWERED) return refused(&result, text);
    labourtool_put(text, "Approved the schedule of ");
    labourtool_put_month(text, approve->month);
    labourtool_put(text, ": ");
    labourtool_put_count(text, approval.shifts, "shift, ", "shifts, ");
    labourtool_put_hm(text, approval.minutes);
    labourtool_put_line(text, " planned.");
    if (approval.late != 0) labourtool_put_line(text, "Approved after the month started.");
    return true;
}

static bool month_arg(const json_value_t *args, int32_t *month, core_buf_t *text) {
    labourtool_arg_t given;
    if (!labourtool_args_known(args, approve_names, sizeof approve_names / sizeof approve_names[0], text)) return false;
    given = labourtool_arg_month(args, "month", month, text);
    if (given == LABOURTOOL_ARG_BAD) return false;
    return given == LABOURTOOL_ARG_GIVEN || labourtool_required("month", text);
}

bool labourtool_approve(labourtool_run_t *run, const json_value_t *args, core_buf_t *text) {
    approve_t approve = {run, 0, 0};
    uint32_t rules_broken = 0;
    size_t count;
    if (!month_arg(args, &approve.month, text)) return false;
    count = blocking_findings(&approve, &rules_broken);
    if (count > 0) return refuse_findings(&approve, count, rules_broken, text);
    if (!contracts_fingerprint(run->contracts, run->shifts, run->cal, approve.month, &run->ctx->fingerprint)) {
        return labourtool_not_recorded(text, "approved");
    }
    if (run->ctx->fingerprint.shifts == 0) {
        labourtool_put(text, "Refused: ");
        labourtool_put_month(text, approve.month);
        return labourtool_fail(text, " has no planned shift of a declared person; nothing approved.");
    }
    if (!collect_rows(&approve)) {
        return labourtool_refuse(text, LABOURTOOL_OBJECT_SCHEDULE, CONTRACTS_REJECT_FULL, "approved");
    }
    if (approve.n_rows != run->ctx->fingerprint.shifts) return labourtool_fail(text, k_changed);
    return stage(&approve, text) && decide(&approve, text);
}
