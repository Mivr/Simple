#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static view_match_plan view_match_broken(void) {
    return (view_match_plan){.fill = view_match_fill_broken, .is_error = 1};
}

static view_match_plan view_match_silence(void) {
    return (view_match_plan){.silent = 1};
}

static view_match_plan view_match_ready(rows_fill_fn fill, bool is_error) {
    return (view_match_plan){.fill = fill, .is_error = is_error ? 1u : 0u};
}

bool view_match_valid_reads(const view_match_subject *subject) {
    const view_match_sources *reads = &subject->reads;
    return subject->scratch != NULL && reads->book != NULL && reads->matches != NULL && reads->ledger != NULL && reads->invoices != NULL &&
           reads->bank != NULL && reads->venue != NULL;
}

static bool view_match_query_ok(const books_answered *answered) {
    bool source = answered->source == BOOKS_FROM_BANK || answered->source == BOOKS_FROM_CASH;
    bool account = answered->account <= BOOKS_ACCOUNTS_MAX && (answered->account == 0u || answered->source == BOOKS_FROM_BANK);
    bool days = answered->from_day <= answered->to_day && (int64_t)answered->to_day - answered->from_day < VIEW_MATCH_RANGE_DAYS;
    return source && account && days && answered->offset <= BOOKS_OFFSET_MAX;
}

static view_match_plan view_match_text_plan(uint32_t tail_bytes) {
    if (tail_bytes == 0u) return view_match_broken();
    return view_match_ready(view_match_fill_text, true);
}

static view_match_plan view_match_suggest_plan(const view_match_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    if (answered->outcome != BOOKS_OUTCOME_READ || tail_bytes != 0u || !view_match_query_ok(answered)) return view_match_broken();
    return view_match_ready(view_match_fill_suggest, false);
}

static bool view_match_apply_lines_hold(const view_match_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    view_match_pick *pick = &subject->scratch->pick;
    if (tail_bytes % PLANNER_APPLY_LINE_BYTES != 0u || tail_bytes / PLANNER_APPLY_LINE_BYTES != answered->item) return false;
    if (answered->item > answered->count) return false;
    for (uint32_t index = 0; index < answered->item; index++) {
        if (!view_match_apply_pick(subject, index, pick)) return false;
    }
    return true;
}

static view_match_plan view_match_apply_plan(const view_match_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && tail_bytes == 0u && answered->refusal == PLANNER_FAIL_CLOSED) {
        return view_match_ready(view_match_fill_apply_closed, true);
    }
    if (answered->outcome != BOOKS_OUTCOME_DONE || !view_match_apply_lines_hold(subject, tail_bytes)) return view_match_broken();
    return view_match_ready(view_match_fill_apply, false);
}

static bool view_match_notes_hold(const view_match_subject *subject, uint32_t tail_bytes) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    const books_answered *answered = subject->answered;
    size_t count = view_match_members_of(subject, answered->match, members);
    uint8_t note = 0;
    uint8_t code = 0;
    if (answered->count == 0u || answered->count != count || tail_bytes != count * PLANNER_NOTE_LINE_BYTES) return false;
    for (uint32_t member = 0; member < count; member++) {
        if (!planner_note_line(subject->text, member, &note, &code)) return false;
    }
    return true;
}

static bool view_match_each_holds(const view_match_subject *subject) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    const books_answered *answered = subject->answered;
    if (answered->count == 0u || answered->count > PLANNER_EACH_MAX) return false;
    for (uint32_t position = 0; position < answered->count; position++) {
        if (view_match_members_of(subject, answered->match + position, members) == 0u) return false;
    }
    return true;
}

static view_match_plan view_match_match_plan(const view_match_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && tail_bytes == 0u && answered->status <= 1u) {
        return view_match_ready(view_match_fill_match_refused, true);
    }
    if (answered->outcome != BOOKS_OUTCOME_DONE || answered->status > 1u) return view_match_broken();
    if (answered->status == 1u) {
        return tail_bytes == 0u && view_match_each_holds(subject) ? view_match_ready(view_match_fill_each, false)
                                                                  : view_match_broken();
    }
    return view_match_notes_hold(subject, tail_bytes) ? view_match_ready(view_match_fill_matched, false) : view_match_broken();
}

static view_match_plan view_match_unmatch_plan(const view_match_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && tail_bytes == 0u) {
        return view_match_ready(view_match_fill_unmatch_refused, true);
    }
    if (answered->outcome == BOOKS_OUTCOME_DONE && view_match_notes_hold(subject, tail_bytes)) {
        return view_match_ready(view_match_fill_dissolved, false);
    }
    return view_match_broken();
}

static bool view_match_voided_holds(const view_match_subject *subject) {
    const books_answered *answered = subject->answered;
    bool known = answered->what == BOOKS_VOID_LINE ? bankbook_line_of(subject->reads.book, answered->subject) != NULL
                                                   : bankbook_statement(subject->reads.book, answered->subject) != NULL;
    bool what = answered->what == BOOKS_VOID_LINE || answered->what == BOOKS_VOID_STATEMENT;
    return what && known && answered->reason >= BOOKS_VOID_DUPLICATE && answered->reason <= BOOKS_VOID_OTHER;
}

static view_match_plan view_match_void_plan(const view_match_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    if (tail_bytes != 0u) return view_match_broken();
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) return view_match_ready(view_match_fill_void_refused, true);
    if (answered->outcome == BOOKS_OUTCOME_DONE && view_match_voided_holds(subject)) {
        return view_match_ready(view_match_fill_voided, false);
    }
    return view_match_broken();
}

static view_match_plan view_match_state_plan(const view_match_subject *subject, uint32_t tail_bytes) {
    if (!view_match_valid_reads(subject)) return view_match_broken();
    switch (subject->answered->call.ticket.tool) {
    case VIEW_MATCH_TOOL_SUGGEST: return view_match_suggest_plan(subject, tail_bytes);
    case VIEW_MATCH_TOOL_APPLY: return view_match_apply_plan(subject, tail_bytes);
    case VIEW_MATCH_TOOL_MATCH: return view_match_match_plan(subject, tail_bytes);
    case VIEW_MATCH_TOOL_UNMATCH: return view_match_unmatch_plan(subject, tail_bytes);
    default: return view_match_void_plan(subject, tail_bytes);
    }
}

view_match_plan view_match_plan_for(const view_match_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (tool < VIEW_MATCH_FIRST_TOOL || tool > VIEW_MATCH_LAST_TOOL) return view_match_silence();
    if (answered->text_bytes != tail_bytes) return view_match_broken();
    if (text) return view_match_text_plan(tail_bytes);
    return view_match_state_plan(subject, tail_bytes);
}

void view_match_fill_text(rows *builder, const void *subject) {
    const view_match_subject *held = subject;
    rows_begin(builder, VIEW_MATCH_SHAPE_TEXT);
    rows_text(builder, VIEW_MATCH_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_match_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_MATCH_SHAPE_TEXT);
    rows_literal(builder, "the bank books are not available.\n");
}

static void view_match_reply(const void *subject, view_match_plan plan, uint64_t conn, ev_out *out) {
    rows_reply reply = {.fill = plan.fill, .subject = subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = view_match_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

void view_match_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    view_match_subject subject = {.answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    view_match_plan plan;
    uint32_t scratch_bytes = 0;
    void *scratch = ev_scratch(out, &scratch_bytes);
    (void)head;
    if (scratch != NULL && scratch_bytes == sizeof(view_match_scratch)) subject.scratch = scratch;
    subject.reads = (view_match_sources){.book = view_match_read_book(view), .matches = view_match_read_matches(view),
                                       .ledger = view_match_read_ledger(view), .invoices = view_match_read_invoices(view),
                                       .bank = view_match_read_bank(view), .venue = view_match_read_venue(view)};
    subject.rules = (rules_inputs){.book = subject.reads.book, .matches = subject.reads.matches,
                                   .ledger = subject.reads.ledger, .invoices = subject.reads.invoices,
                                   .bank = subject.reads.bank, .draft = NULL};
    plan = view_match_plan_for(&subject, tail_bytes);
    if (plan.silent != 0u) return;
    view_match_reply(&subject, plan, event->call.ticket.conn, out);
}
