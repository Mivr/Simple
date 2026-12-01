#include "systems/club/books/booktool/src/booktool_match.h"

static uint32_t first_cash(const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (booktool_member_kind(run, member) == RECON_CASH) return booktool_member_ref(run, member);
    }
    return 0;
}

static void put_note(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    uint32_t ref = booktool_member_ref(run, member);
    switch (booktool_member_note(run, member)) {
    case BOOKTOOL_NOTE_BANK:
        booktool_put(text, "Invoice ");
        core_buf_put_u64(text, ref);
        booktool_put_line(text, " is now marked paid by bank (it had no payment link).");
        break;
    case BOOKTOOL_NOTE_CASH:
        booktool_put(text, "Invoice ");
        core_buf_put_u64(text, ref);
        booktool_put(text, " is now linked to cash entry ");
        core_buf_put_u64(text, first_cash(run, plan));
        booktool_put_line(text, ".");
        break;
    case BOOKTOOL_NOTE_PAID:
        booktool_put(text, "Request ");
        core_buf_put_u64(text, ref);
        booktool_put_line(text, " is now marked paid.");
        break;
    default: break;
    }
}

static void put_warning(core_buf_t *text, const booktool_run_t *run, size_t member) {
    bool invoice = booktool_member_kind(run, member) == RECON_INVOICE;
    if (booktool_member_note(run, member) != BOOKTOOL_NOTE_WARNED) return;
    booktool_put(text, invoice ? "Warning: invoice " : "Warning: request ");
    core_buf_put_u64(text, booktool_member_ref(run, member));
    booktool_put(text, invoice ? " was not linked (reason " : " was not marked paid (reason ");
    core_buf_put_u64(text, booktool_member_code(run, member));
    booktool_put_line(text, ").");
}

void booktool_put_notes(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) put_note(text, run, plan, member);
}

void booktool_put_warnings(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) put_warning(text, run, member);
}

static int64_t money_of_match(const booktool_run_t *run, uint32_t match) {
    size_t count = recon_members(run->recon, match, run->ctx->members, RECON_MATCH_MEMBERS_MAX), position;
    int64_t sum = 0;
    for (position = 0; position < count; position++) {
        if (booktool_is_money(run->ctx->members[position]->kind)) sum += run->ctx->members[position]->amount_cents;
    }
    return sum;
}

static void put_explained(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member, listed = 0;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        if (booktool_is_money(kind)) continue;
        if (listed++ > 0) booktool_put(text, ", ");
        if (kind == RECON_REASON) {
            booktool_put_why(text, run, &plan->why);
        } else {
            booktool_put_item(text, run, kind, booktool_member_ref(run, member));
        }
    }
    if (listed == 0) booktool_put(text, "each other");
}

static void put_documents(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        booktool_put_money_line(text, run, kind, booktool_member_ref(run, member));
    }
    for (member = 0; member < plan->n_members; member++) {
        if (booktool_member_kind(run, member) != RECON_INVOICE) continue;
        booktool_put_invoice_line(text, run, booktool_member_ref(run, member));
    }
    for (member = 0; member < plan->n_members; member++) {
        if (booktool_member_kind(run, member) != RECON_REQUEST) continue;
        booktool_put_request_line(text, run, booktool_member_ref(run, member));
    }
}

static void put_matched(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, uint32_t match,
                        bool note_ok) {
    booktool_put(text, "Matched ");
    core_buf_put_u64(text, plan->n_members);
    booktool_put(text, " items as match ");
    core_buf_put_u64(text, match);
    booktool_put(text, ": money ");
    booktool_put_euro(text, money_of_match(run, match));
    booktool_put(text, ", explained by ");
    put_explained(text, run, plan);
    booktool_put_line(text, ".");
    put_documents(text, run, plan);
    booktool_put_notes(text, run, plan);
    if (!note_ok) booktool_put_line(text, "Warning: the note was not recorded completely.");
    booktool_put_warnings(text, run, plan);
}

static bool match_one(booktool_run_t *run, const booktool_plan_t *plan, core_buf_t *text) {
    booktool_failure_t failure = booktool_check(run, plan);
    bool note_ok = true;
    if (failure.kind != BOOKTOOL_FAIL_NONE) return booktool_refuse_failure(text, run, plan, &failure);
    failure = booktool_commit(run, plan, &note_ok);
    if (failure.kind != BOOKTOOL_FAIL_NONE) return booktool_refuse_failure(text, run, plan, &failure);
    booktool_link(run, plan, failure.match);
    put_matched(text, run, plan, failure.match, note_ok);
    return true;
}

static size_t money_count(const booktool_query_t *query) {
    return (query->line_ids == NULL ? 0 : json_len(query->line_ids)) +
           (query->cash_ids == NULL ? 0 : json_len(query->cash_ids));
}

static void money_at(const booktool_query_t *query, size_t position, uint8_t *kind, uint32_t *ref) {
    size_t lines = query->line_ids == NULL ? 0 : json_len(query->line_ids);
    *ref = 0;
    *kind = position < lines ? RECON_LINE : RECON_CASH;
    if (*kind == RECON_LINE) {
        (void)booktool_whole_number(json_at(query->line_ids, position), 1, BANKBOOK_LINES_CAP, ref);
        return;
    }
    (void)booktool_whole_number(json_at(query->cash_ids, position - lines), 1, LEDGER_ENTRIES_CAP, ref);
}

static void plan_money(const booktool_run_t *run, const booktool_query_t *query, size_t position,
                       booktool_plan_t *plan) {
    uint8_t kind = 0;
    uint32_t ref = 0;
    *plan = query->plan;
    plan->n_members = 0;
    money_at(query, position, &kind, &ref);
    (void)booktool_plan_add(run, plan, kind, ref);
    (void)booktool_plan_add(run, plan, RECON_REASON, 0);
}

static void put_each_line(core_buf_t *text, const booktool_run_t *run, const booktool_query_t *query,
                          size_t position) {
    const recon_member_rec_t *money;
    uint32_t match = run->ctx->lines[BOOKTOOL_KEPT_AT + position];
    size_t count = recon_members(run->recon, match, run->ctx->members, RECON_MATCH_MEMBERS_MAX);
    booktool_put(text, "Match ");
    core_buf_put_u64(text, match);
    booktool_put(text, ": ");
    if (count > 0) {
        money = run->ctx->members[0];
        booktool_put_item(text, run, money->kind, money->ref);
        core_buf_put_char(text, ' ');
        booktool_put_signed_money(text, run, money->kind, money->ref);
    }
    booktool_put(text, ", reason ");
    core_buf_put_str(text, recon_reason_name(query->plan.why.reason));
    core_buf_put_char(text, '\n');
}

static void put_each(core_buf_t *text, const booktool_run_t *run, const booktool_query_t *query, bool note_ok) {
    size_t count = money_count(query), position;
    uint8_t kind = 0;
    uint32_t ref = 0;
    booktool_put(text, "Made ");
    core_buf_put_u64(text, count);
    booktool_put_line(text, " matches:");
    for (position = 0; position < count; position++) put_each_line(text, run, query, position);
    for (position = 0; position < count; position++) {
        money_at(query, position, &kind, &ref);
        booktool_put_money_line(text, run, kind, ref);
    }
    if (!note_ok) booktool_put_line(text, "Warning: the note was not recorded completely.");
}

static bool each_checked(booktool_run_t *run, const booktool_query_t *query, core_buf_t *text) {
    size_t count = money_count(query), position;
    booktool_plan_t plan;
    for (position = 0; position < count; position++) {
        booktool_failure_t failure;
        plan_money(run, query, position, &plan);
        failure = booktool_check(run, &plan);
        if (failure.kind != BOOKTOOL_FAIL_NONE) return booktool_refuse_failure(text, run, &plan, &failure);
    }
    return true;
}

static bool match_each(booktool_run_t *run, const booktool_query_t *query, core_buf_t *text) {
    size_t count = money_count(query), position;
    bool note_ok = true, this_note = true;
    booktool_plan_t plan;
    if (!each_checked(run, query, text)) return false;
    for (position = 0; position < count; position++) {
        booktool_failure_t failure;
        plan_money(run, query, position, &plan);
        failure = booktool_commit(run, &plan, &this_note);
        note_ok = note_ok && this_note;
        if (failure.kind == BOOKTOOL_FAIL_NONE) {
            run->ctx->lines[BOOKTOOL_KEPT_AT + position] = failure.match;
            continue;
        }
        booktool_put(text, "Made ");
        core_buf_put_u64(text, position);
        booktool_put(text, " of ");
        core_buf_put_u64(text, count);
        booktool_put(text, " matches; then: ");
        return booktool_refuse_failure(text, run, &plan, &failure);
    }
    put_each(text, run, query, note_ok);
    return true;
}

bool booktool_match(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    booktool_query_t query;
    if (!booktool_matching(run, text) || !booktool_read_match(run, args, &query, text)) return false;
    if (query.each) return match_each(run, &query, text);
    return match_one(run, &query.plan, text);
}
