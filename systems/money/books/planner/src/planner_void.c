#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

static bool planner_void_holds(const books_void *event) {
    return planner_call_holds(&event->call) && event->reserved == 0u;
}

static uint32_t planner_lines_used(const planner_run *run) {
    uint32_t count = run->rules.book->n_lines;
    return count < BOOKS_LINES_MAX ? count : BOOKS_LINES_MAX;
}

static uint32_t planner_matched_line(const planner_run *run, const books_void *event, uint32_t *match) {
    *match = 0;
    if (event->what == BOOKS_VOID_LINE) {
        *match = rules_first_match_of(&run->rules, BOOKS_MEMBER_LINE, event->target);
        return *match != 0u ? event->target : 0u;
    }
    if (event->what != BOOKS_VOID_STATEMENT) return 0;
    for (uint32_t line = 1; line <= planner_lines_used(run); line++) {
        if (run->rules.book->lines[line - 1u].line.statement != event->target) continue;
        *match = rules_first_match_of(&run->rules, BOOKS_MEMBER_LINE, line);
        if (*match != 0u) return line;
    }
    return 0;
}

static bool planner_already_voided(const planner_run *run, const books_void *event) {
    const books_bankbook_line_set *line = NULL;
    const books_bankbook_statement_set *statement = NULL;
    if (event->what == BOOKS_VOID_LINE) line = bankbook_line_of(run->rules.book, event->target);
    if (event->what == BOOKS_VOID_STATEMENT) statement = bankbook_statement(run->rules.book, event->target);
    if (line != NULL) return line->void_reason != 0u;
    return statement != NULL && statement->void_reason != 0u;
}

static bool planner_void_refused_before(planner_run *run, const books_void *event, books_answered *answered) {
    uint32_t match = 0, line = planner_matched_line(run, event, &match);
    planner_failure failure = planner_failing(PLANNER_FAIL_IN_MATCH, 0, 0, match);
    if (line != 0u) {
        answered->subject = line;
        planner_refuse(run, answered, &failure);
        return true;
    }
    if (!planner_already_voided(run, event)) return false;
    failure.kind = PLANNER_FAIL_ALREADY_VOIDED;
    planner_refuse(run, answered, &failure);
    return true;
}

static bool planner_void_rejected(planner_run *run, const bankbook_voiding *voiding, books_answered *answered) {
    uint8_t problem = bankbook_void_problem(run->rules.book, voiding);
    books_bankbook_rejected rejected;
    planner_failure failure = planner_failing(PLANNER_FAIL_REJECTED, 0, problem, 0);
    if (problem == BANKBOOK_VALID) return false;
    memset(&rejected, 0, sizeof rejected);
    rejected.subject = voiding->target;
    rejected.request = BOOKS_REQUEST_VOID;
    rejected.reason = problem;
    if (!planner_emit_bankbook_rejected(run->out, &rejected)) return true;
    if (problem == BOOKS_BANKBOOK_REJECT_CLOSED) {
        answered->month_day = planner_day_or_zero(bankbook_void_day(run->rules.book, voiding));
    }
    planner_refuse(run, answered, &failure);
    return true;
}

static void planner_void_run(planner_run *run, const books_void *event, books_answered *answered) {
    bankbook_voiding voiding = {.target = event->target, .what = event->what, .reason = event->reason,
                                .person = run->person};
    books_bankbook_voided voided;
    answered->what = event->what <= BOOKS_VOID_STATEMENT ? event->what : 0u;
    answered->subject = event->target;
    answered->reason = event->reason;
    if (planner_void_refused_before(run, event, answered)) return;
    if (planner_void_rejected(run, &voiding, answered)) return;
    memset(&voided, 0, sizeof voided);
    voided.target = event->target;
    voided.what = event->what;
    voided.reason = event->reason;
    voided.person = run->person;
    if (!planner_emit_voided(run->out, &voided)) return;
    planner_answer(run, answered, 0);
}

void planner_on_void(const ev_view *view, const ev_head *head, const books_void *event, ev_out *out) {
    books_answered answered = planner_answer_of(&event->call, BOOKS_OUTCOME_DONE);
    planner_run run;
    if (!planner_void_holds(event)) return;
    if (!planner_run_open(&run, view, head, out)) {
        planner_broken(out, &event->call);
        return;
    }
    run.person = event->call.ticket.person;
    planner_void_run(&run, event, &answered);
}
