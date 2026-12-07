#include <string.h>

#include "systems/money/books/view_match/tests/view_match_model.h"

static const recon_member *shared_members[RECON_MATCH_MEMBERS_MAX];
static rules_plan shared_plan;

static int64_t money_of(const recon_member *const *members, size_t count) {
    int64_t sum = 0;
    for (size_t place = 0; place < count; place++) {
        if (rules_is_money(members[place]->kind)) sum = match_model_add(sum, members[place]->amount_cents);
    }
    return sum;
}

static void explained(const model_state *state, const recon_member *const *members, size_t count) {
    size_t listed = 0;
    for (size_t place = 0; place < count; place++) {
        model_why why = {members[place]->reason, members[place]->undocumented, members[place]->night, members[place]->payee};
        if (rules_is_money(members[place]->kind)) continue;
        if (listed++ > 0u) match_model_put(", ");
        if (members[place]->kind == BOOKS_MEMBER_REASON) {
            match_model_put("reason ");
            model_why_words(state, &why);
        } else {
            model_item(members[place]->kind, members[place]->ref);
        }
    }
    if (listed == 0u) match_model_put("each other");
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
    match_model_put("Matched ");
    match_model_u64(answered->count);
    match_model_put(" items as match ");
    match_model_u64(answered->match);
    match_model_put(": money ");
    model_eur(money_of(members, count));
    match_model_put(", explained by ");
    explained(state, members, count);
    match_model_put(".\n");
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
    match_model_put("Match ");
    match_model_u64(match);
    match_model_put(": ");
    if (count > 0u) {
        model_item(members[0]->kind, members[0]->ref);
        match_model_put(" ");
        model_signed(state, members[0]->kind, members[0]->ref);
    }
    match_model_put(", reason ");
    model_put_bytes(name.ptr, name.len);
    match_model_put("\n");
}

static void each_money_line(const model_state *state, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    if (model_members(state, match, members) > 0u) model_money_line(state, members[0]->kind, members[0]->ref);
}

void model_each(const model_state *state, const books_answered *answered) {
    match_model_put("Made ");
    match_model_u64(answered->count);
    match_model_put(" matches:\n");
    for (uint32_t position = 0; position < answered->count; position++) each_line(state, answered, answered->match + position);
    for (uint32_t position = 0; position < answered->count; position++) each_money_line(state, answered->match + position);
}

void model_match_refused(const model_state *state, const books_answered *answered) {
    model_failure failure;
    model_failure_of(state, answered, &failure);
    if (answered->status != 0u) failure.members = MODEL_EACH;
    if (answered->status != 0u && answered->added != 0u) {
        match_model_put("Made ");
        match_model_u64(answered->offset);
        match_model_put(" of ");
        match_model_u64(answered->count);
        match_model_put(" matches; then: ");
    }
    if (failure.kind == PLANNER_FAIL_NOT_RECORDED) {
        match_model_put("Not matched: the change could not be recorded.\n");
        return;
    }
    match_model_refusal(&failure);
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
    match_model_put("Dissolved match ");
    match_model_u64(call->answered->match);
    match_model_put(".\n");
    for (size_t place = 0; place < count; place++) model_money_line(state, members[place]->kind, members[place]->ref);
    member_lines(state, members, count);
    removals(call, planned, call->answered->match, false);
    removals(call, planned, call->answered->match, true);
}

void model_unmatch_refused(const model_state *state, const books_answered *answered) {
    model_failure failure;
    model_failure_of(state, answered, &failure);
    if (failure.kind == PLANNER_FAIL_NOT_RECORDED) {
        match_model_put("Not dissolved: the change could not be recorded.\n");
        return;
    }
    if (failure.kind != PLANNER_FAIL_DISSOLVED) {
        match_model_refusal(&failure);
        return;
    }
    match_model_put("Refused: match ");
    match_model_u64(failure.match);
    match_model_put(" is already dissolved; nothing changed.\n");
}

static void what_text(const books_answered *answered) {
    match_model_put(answered->what == BOOKS_VOID_LINE ? "line " : "statement ");
    match_model_u64(answered->subject);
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
    match_model_put("Voided ");
    what_text(answered);
    if (answered->what != BOOKS_VOID_LINE && statement != NULL) {
        match_model_put(" of ");
        model_label(state->book, statement->account);
        match_model_put(", ");
        match_model_date(statement->from_day);
        match_model_put(" to ");
        match_model_date(statement->to_day);
        match_model_put(", and its ");
        match_model_count(lines_of(state->book, answered->subject), "line", "lines");
    }
    match_model_put(" (");
    match_model_put(words[(answered->reason - 1u) % 3u]);
    match_model_put(").\n");
    if (answered->what == BOOKS_VOID_LINE) model_money_line(state, BOOKS_MEMBER_LINE, answered->subject);
}

static void void_rejected(const books_answered *answered) {
    if (answered->reopens == BOOKS_BANKBOOK_REJECT_VOIDED) {
        match_model_put("Refused: ");
        what_text(answered);
        match_model_put(" is already voided; nothing changed.\n");
    } else if (answered->reopens == BOOKS_BANKBOOK_REJECT_CLOSED) {
        match_model_put("Refused: ");
        match_model_month(answered->month_day);
        match_model_put(" is closed; reopen it first. Nothing changed.\n");
    } else if (answered->reopens == BOOKS_BANKBOOK_REJECT_BAD_FIELD) {
        match_model_put("Refused: ");
        match_model_put(answered->what == BOOKS_VOID_LINE ? "the line" : "the statement");
        match_model_put(" is not valid (a field outside its limits); nothing changed.\n");
    } else if (answered->reopens == BOOKS_BANKBOOK_REJECT_UNKNOWN) {
        match_model_put("Refused: the account, statement or line is not known; nothing changed.\n");
    } else {
        match_model_put("Refused: the change is not valid (reason ");
        match_model_u64(answered->reopens);
        match_model_put("); nothing changed.\n");
    }
}

void model_void_refused(const books_answered *answered) {
    if (answered->refusal == PLANNER_FAIL_IN_MATCH) {
        match_model_put("Refused: line ");
        match_model_u64(answered->subject);
        match_model_put(" is in match ");
        match_model_u64(answered->match);
        match_model_put("; dissolve it with unmatch first. Nothing changed.\n");
    } else if (answered->refusal == PLANNER_FAIL_ALREADY_VOIDED) {
        match_model_put("Refused: ");
        what_text(answered);
        match_model_put(" is already voided; nothing changed.\n");
    } else if (answered->refusal == PLANNER_FAIL_REJECTED) {
        void_rejected(answered);
    } else {
        match_model_put("Not voided: the change could not be recorded.\n");
    }
}

void model_listed(const model_state *state, const books_match_member *member, const model_why *why) {
    if (member->kind == BOOKS_MEMBER_REASON) {
        match_model_put("reason ");
        model_why_words(state, why);
        return;
    }
    if (member->kind == BOOKS_MEMBER_CASH) {
        match_model_put("cash ");
        match_model_u64(member->ref);
    } else {
        model_item(member->kind, member->ref);
    }
    if (member->kind != BOOKS_MEMBER_LINE && member->kind != BOOKS_MEMBER_CASH) return;
    match_model_put(" ");
    model_signed(state, member->kind, member->ref);
}

void model_match_items(const model_state *state, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = model_members(state, match, members);
    for (size_t place = 0; place < count; place++) {
        books_match_member entry = {.ref = members[place]->ref, .kind = members[place]->kind};
        model_why why = {members[place]->reason, members[place]->undocumented, members[place]->night, 0};
        if (place > 0u) match_model_put(", ");
        model_listed(state, &entry, &why);
    }
}
