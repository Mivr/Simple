#include <string.h>

#include "systems/money/books/view_match/tests/view_match_model.h"

static const recon_member *shared_members[RECON_MATCH_MEMBERS_MAX];
static rules_plan shared_plan;

static int64_t money_of(const recon_member *const *members, size_t count) {
    int64_t sum = 0;
    for (size_t place = 0; place < count; place++) {
        if (rules_is_money(members[place]->kind)) sum = model_add(sum, members[place]->amount_cents);
    }
    return sum;
}

static void explained(const model_state *state, const recon_member *const *members, size_t count) {
    size_t listed = 0;
    for (size_t place = 0; place < count; place++) {
        model_why why = {members[place]->reason, members[place]->undocumented, members[place]->night, members[place]->payee};
        if (rules_is_money(members[place]->kind)) continue;
        if (listed++ > 0u) model_put(", ");
        if (members[place]->kind == BOOKS_MEMBER_REASON) {
            model_put("reason ");
            model_why_words(state, &why);
        } else {
            model_item(members[place]->kind, members[place]->ref);
        }
    }
    if (listed == 0u) model_put("each other");
}

void model_matched(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    const recon_member **members = shared_members;
    size_t count = model_members(state, answered->match, members);
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    rules_plan *planned = &shared_plan;
    uint8_t note = 0;
    uint8_t code = 0;
    model_plan_of(planned, members, count);
    model_put("Matched ");
    model_u64(answered->count);
    model_put(" items as match ");
    model_u64(answered->match);
    model_put(": money ");
    model_eur(money_of(members, count));
    model_put(", explained by ");
    explained(state, members, count);
    model_put(".\n");
    model_documents(state, members, count);
    for (uint32_t member = 0; member < count; member++) {
        if (planner_note_line(tail, member, &note, &code)) model_note(planned, member, note, answered->match);
    }
    for (uint32_t member = 0; member < count; member++) {
        if (planner_note_line(tail, member, &note, &code)) model_warning(planned, member, note, code);
    }
}

static void each_line(const model_state *state, const books_answered *answered, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = model_members(state, match, members);
    core_str_t name = recon_reason_name(answered->reason);
    model_put("Match ");
    model_u64(match);
    model_put(": ");
    if (count > 0u) {
        model_item(members[0]->kind, members[0]->ref);
        model_put(" ");
        model_signed(state, members[0]->kind, members[0]->ref);
    }
    model_put(", reason ");
    model_put_bytes(name.ptr, name.len);
    model_put("\n");
}

static void each_money_line(const model_state *state, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    if (model_members(state, match, members) > 0u) model_money_line(state, members[0]->kind, members[0]->ref);
}

void model_each(const model_state *state, const books_answered *answered) {
    model_put("Made ");
    model_u64(answered->count);
    model_put(" matches:\n");
    for (uint32_t position = 0; position < answered->count; position++) each_line(state, answered, answered->match + position);
    for (uint32_t position = 0; position < answered->count; position++) each_money_line(state, answered->match + position);
}

void model_match_refused(const model_state *state, const books_answered *answered) {
    model_failure failure;
    model_failure_of(state, answered, &failure);
    if (answered->status != 0u) failure.members = MODEL_EACH;
    if (answered->status != 0u && answered->added != 0u) {
        model_put("Made ");
        model_u64(answered->offset);
        model_put(" of ");
        model_u64(answered->count);
        model_put(" matches; then: ");
    }
    if (failure.kind == PLANNER_FAIL_NOT_RECORDED) {
        model_put("Not matched: the change could not be recorded.\n");
        return;
    }
    model_refusal(&failure);
}

static void removals(const model_call *call, const rules_plan *plan, uint32_t match, bool warnings) {
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    for (uint32_t member = 0; member < plan->count && member < RULES_PLAN_MAX; member++) {
        uint8_t note = 0;
        uint8_t code = 0;
        if (!planner_note_line(tail, member, &note, &code)) note = PLANNER_NOTE_NONE;
        if (warnings) model_removal_warning(plan, member, note, code); else model_removed(plan, member, note, match);
    }
}

static void member_lines(const model_state *state, const recon_member *const *members, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_INVOICE) model_invoice_line_of(state, members[place]->ref);
        if (members[place]->kind == BOOKS_MEMBER_REQUEST) model_request_line_of(state, members[place]->ref);
        if (members[place]->kind == BOOKS_MEMBER_REASON) model_reason_line(state, members[place]);
    }
}

void model_dissolved(const model_state *state, const model_call *call) {
    const recon_member **members = shared_members;
    size_t count = model_members(state, call->answered->match, members);
    rules_plan *planned = &shared_plan;
    model_plan_of(planned, members, count);
    model_put("Dissolved match ");
    model_u64(call->answered->match);
    model_put(".\n");
    for (size_t place = 0; place < count; place++) model_money_line(state, members[place]->kind, members[place]->ref);
    member_lines(state, members, count);
    removals(call, planned, call->answered->match, false);
    removals(call, planned, call->answered->match, true);
}

void model_unmatch_refused(const model_state *state, const books_answered *answered) {
    model_failure failure;
    model_failure_of(state, answered, &failure);
    if (failure.kind == PLANNER_FAIL_NOT_RECORDED) {
        model_put("Not dissolved: the change could not be recorded.\n");
        return;
    }
    if (failure.kind != PLANNER_FAIL_DISSOLVED) {
        model_refusal(&failure);
        return;
    }
    model_put("Refused: match ");
    model_u64(failure.match);
    model_put(" is already dissolved; nothing changed.\n");
}

static void what_text(const books_answered *answered) {
    model_put(answered->what == BOOKS_VOID_LINE ? "line " : "statement ");
    model_u64(answered->subject);
}

static uint32_t lines_of(const bankbook_book *book, uint32_t statement) {
    uint32_t count = 0;
    for (uint32_t line = 1; line <= book->n_lines && line <= BOOKS_LINES_MAX; line++) {
        const books_bankbook_line_set *held = bankbook_line_of(book, line);
        if (held != NULL && held->statement == statement) count++;
    }
    return count;
}

void model_voided(const model_state *state, const books_answered *answered) {
    static const char *const words[] = {"duplicate", "wrong_import", "other"};
    const books_bankbook_statement_set *statement = bankbook_statement(state->book, answered->subject);
    model_put("Voided ");
    what_text(answered);
    if (answered->what != BOOKS_VOID_LINE && statement != NULL) {
        model_put(" of ");
        model_label(state->book, statement->account);
        model_put(", ");
        model_date(statement->from_day);
        model_put(" to ");
        model_date(statement->to_day);
        model_put(", and its ");
        model_count(lines_of(state->book, answered->subject), "line", "lines");
    }
    model_put(" (");
    model_put(words[(answered->reason - 1u) % 3u]);
    model_put(").\n");
    if (answered->what == BOOKS_VOID_LINE) model_money_line(state, BOOKS_MEMBER_LINE, answered->subject);
}

static void void_rejected(const books_answered *answered) {
    if (answered->reopens == BOOKS_BANKBOOK_REJECT_VOIDED) {
        model_put("Refused: ");
        what_text(answered);
        model_put(" is already voided; nothing changed.\n");
    } else if (answered->reopens == BOOKS_BANKBOOK_REJECT_CLOSED) {
        model_put("Refused: ");
        model_month(answered->month_day);
        model_put(" is closed; reopen it first. Nothing changed.\n");
    } else if (answered->reopens == BOOKS_BANKBOOK_REJECT_BAD_FIELD) {
        model_put("Refused: ");
        model_put(answered->what == BOOKS_VOID_LINE ? "the line" : "the statement");
        model_put(" is not valid (a field outside its limits); nothing changed.\n");
    } else if (answered->reopens == BOOKS_BANKBOOK_REJECT_UNKNOWN) {
        model_put("Refused: the account, statement or line is not known; nothing changed.\n");
    } else {
        model_put("Refused: the change is not valid (reason ");
        model_u64(answered->reopens);
        model_put("); nothing changed.\n");
    }
}

void model_void_refused(const books_answered *answered) {
    if (answered->refusal == PLANNER_FAIL_IN_MATCH) {
        model_put("Refused: line ");
        model_u64(answered->subject);
        model_put(" is in match ");
        model_u64(answered->match);
        model_put("; dissolve it with unmatch first. Nothing changed.\n");
    } else if (answered->refusal == PLANNER_FAIL_ALREADY_VOIDED) {
        model_put("Refused: ");
        what_text(answered);
        model_put(" is already voided; nothing changed.\n");
    } else if (answered->refusal == PLANNER_FAIL_REJECTED) {
        void_rejected(answered);
    } else {
        model_put("Not voided: the change could not be recorded.\n");
    }
}

void model_listed(const model_state *state, const books_match_member *member, const model_why *why) {
    if (member->kind == BOOKS_MEMBER_REASON) {
        model_put("reason ");
        model_why_words(state, why);
        return;
    }
    if (member->kind == BOOKS_MEMBER_CASH) {
        model_put("cash ");
        model_u64(member->ref);
    } else {
        model_item(member->kind, member->ref);
    }
    if (member->kind != BOOKS_MEMBER_LINE && member->kind != BOOKS_MEMBER_CASH) return;
    model_put(" ");
    model_signed(state, member->kind, member->ref);
}

void model_match_items(const model_state *state, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = model_members(state, match, members);
    for (size_t place = 0; place < count; place++) {
        books_match_member entry = {.ref = members[place]->ref, .kind = members[place]->kind};
        model_why why = {members[place]->reason, members[place]->undocumented, members[place]->night, 0};
        if (place > 0u) model_put(", ");
        model_listed(state, &entry, &why);
    }
}
