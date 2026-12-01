#include <string.h>

#include "systems/club/books/booktool/src/booktool_match.h"

enum { MATCH_TAIL_BYTES = 24 };

typedef struct {
    uint32_t match;
    core_str_t why;
    size_t n_members;
} booktool_dissolving_t;

static bool read_match_id(const booktool_run_t *run, const json_value_t *args, uint32_t *match, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "match_id");
    if (given == NULL) return booktool_required("match_id", text);
    if (!booktool_whole_number(given, 1, RECON_MATCHES_CAP, match)) {
        booktool_put_bad_whole(text, "match_id", 1, RECON_MATCHES_CAP);
        return false;
    }
    if (recon_match(run->recon, *match) != NULL) return true;
    booktool_put(text, "match_id: no match ");
    core_buf_put_u64(text, *match);
    return booktool_fail(text, ".");
}

static bool read_why(const json_value_t *args, core_str_t *why, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "why");
    if (given == NULL) return booktool_required("why", text);
    if (json_get_str(given, why) && why->len > 0 && why->len <= RECON_NOTE_MAX && booktool_printable(*why)) {
        return true;
    }
    return booktool_fail(text, "why: give 1 to 160 bytes of text without line breaks.");
}

static bool read_dissolving(const booktool_run_t *run, const json_value_t *args, booktool_dissolving_t *dissolving,
                            core_buf_t *text) {
    static const char *const names[] = {"match_id", "why"};
    memset(dissolving, 0, sizeof *dissolving);
    if (!booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    return read_match_id(run, args, &dissolving->match, text) && read_why(args, &dissolving->why, text);
}

static void load_members(const booktool_run_t *run, booktool_plan_t *plan, uint32_t match) {
    size_t count = recon_members(run->recon, match, run->ctx->members, RECON_MATCH_MEMBERS_MAX), position;
    booktool_plan_reset(plan);
    for (position = 0; position < count; position++) {
        const recon_member_rec_t *member = run->ctx->members[position];
        (void)booktool_plan_add(run, plan, member->kind, member->ref);
        if (member->kind == RECON_REASON) plan->why.reason = member->reason;
    }
}

static int32_t closed_money_day(const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        int32_t day;
        if (!booktool_is_money(kind) || run->months == NULL) continue;
        day = booktool_money_day(run, kind, booktool_member_ref(run, member));
        if (monthend_month_closed(run->months, day)) return day;
    }
    return 0;
}

static bool refused_before(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                           uint32_t match) {
    const recon_match_t *record = recon_match(run->recon, match);
    int32_t closed = closed_money_day(run, plan);
    if ((record->flags & RECON_MATCH_DISSOLVED) != 0) {
        booktool_put(text, "Refused: match ");
        core_buf_put_u64(text, match);
        return booktool_fail(text, " is already dissolved; nothing changed.");
    }
    if (closed == 0) return true;
    booktool_put(text, "Refused: ");
    booktool_put_month(text, closed);
    return booktool_fail(text, " is closed; reopen it first. Nothing changed.");
}

static bool names_match(core_str_t note, uint32_t match) {
    char tail[MATCH_TAIL_BYTES];
    core_buf_t written;
    core_str_t expected;
    if (note.len < 5u || memcmp(note.ptr, "bank ", 5u) != 0 || !core_buf_init(&written, tail, sizeof tail)) {
        return false;
    }
    booktool_put(&written, ", match ");
    core_buf_put_u64(&written, match);
    expected = core_buf_str(&written);
    return note.len > expected.len && memcmp(note.ptr + note.len - expected.len, expected.ptr, expected.len) == 0;
}

static bool cash_of_match(const booktool_run_t *run, const booktool_plan_t *plan, uint32_t entry) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (booktool_member_kind(run, member) == RECON_CASH && booktool_member_ref(run, member) == entry) return true;
    }
    return false;
}

static uint8_t made_link(const booktool_run_t *run, const booktool_plan_t *plan, uint32_t invoice, uint32_t match) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    core_str_t note = {NULL, 0};
    if (record == NULL) return BOOKTOOL_NOTE_NONE;
    if (record->paid_by == INVOICES_PAID_BY_LEDGER && cash_of_match(run, plan, record->paid_ref)) {
        return BOOKTOOL_NOTE_CASH;
    }
    if (record->paid_by != INVOICES_PAID_ELSEWHERE || run->invoice_texts == NULL) return BOOKTOOL_NOTE_NONE;
    note = invoices_text(run->invoice_texts, invoice, INVOICES_FIELD_PERSON_NOTE);
    return names_match(note, match) ? BOOKTOOL_NOTE_BANK : BOOKTOOL_NOTE_NONE;
}

static void unlink_invoice(booktool_run_t *run, const booktool_plan_t *plan, size_t member, uint32_t match) {
    uint32_t invoice = booktool_member_ref(run, member);
    uint8_t made = made_link(run, plan, invoice, match);
    invoices_payment_t payment;
    booktool_result_t result;
    if (made == BOOKTOOL_NOTE_NONE) return;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.person = run->ctx->env.call->person;
    payment.paid_by = INVOICES_PAID_BY_NONE;
    payment.decided_utc = run->now_utc;
    result = booktool_submit(run->ctx, INVOICES_SET_PAYMENT, &payment, sizeof payment, INVOICES_PAYMENT_SET);
    if (result.outcome == BOOKTOOL_ANSWERED) {
        booktool_member_mark(run, member, made == BOOKTOOL_NOTE_CASH ? BOOKTOOL_NOTE_CASH : BOOKTOOL_NOTE_REMOVED, 0);
        return;
    }
    booktool_member_mark(run, member, BOOKTOOL_NOTE_WARNED, result.outcome == BOOKTOOL_REFUSED ? result.reason : 0);
}

static bool dissolve(booktool_run_t *run, const booktool_dissolving_t *dissolving, const booktool_plan_t *plan,
                     core_buf_t *text, bool *why_ok) {
    booktool_text_target_t target = {RECON_PUT_TEXT, RECON_TEXT_SET, dissolving->match, RECON_TEXT_DISSOLVE};
    booktool_failure_t failure = {BOOKTOOL_FAIL_REJECTED, (uint8_t)plan->n_members, 0, dissolving->match};
    recon_dissolve_t command;
    booktool_result_t result;
    memset(&command, 0, sizeof command);
    command.match = dissolving->match;
    command.person = run->ctx->env.call->person;
    command.decided_utc = run->now_utc;
    command.reason_len = (uint8_t)dissolving->why.len;
    result = booktool_submit(run->ctx, RECON_DISSOLVE, &command, sizeof command, RECON_DISSOLVED);
    if (result.outcome == BOOKTOOL_REFUSED) {
        failure.reason = result.reason;
        return booktool_refuse_failure(text, run, plan, &failure);
    }
    if (result.outcome != BOOKTOOL_ANSWERED) return booktool_not_recorded(text, "dissolved");
    *why_ok = booktool_send_parts(run->ctx, &target, dissolving->why, &result);
    return true;
}

static void put_member_line(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, size_t member,
                            const recon_member_rec_t *record) {
    uint8_t kind = booktool_member_kind(run, member);
    uint32_t ref = booktool_member_ref(run, member);
    (void)plan;
    if (kind == RECON_INVOICE) booktool_put_invoice_line(text, run, ref);
    if (kind == RECON_REQUEST) booktool_put_request_line(text, run, ref);
    if (kind == RECON_REASON) booktool_put_reason_line(text, run, record);
}

static void put_removed(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, size_t member,
                        uint32_t match) {
    uint8_t note = booktool_member_note(run, member);
    size_t other;
    if (note != BOOKTOOL_NOTE_CASH && note != BOOKTOOL_NOTE_REMOVED) return;
    booktool_put(text, "Removed the payment link of invoice ");
    core_buf_put_u64(text, booktool_member_ref(run, member));
    if (note == BOOKTOOL_NOTE_REMOVED) {
        booktool_put(text, " (paid by bank, match ");
    } else {
        booktool_put(text, " (cash entry ");
        for (other = 0; other < plan->n_members && booktool_member_kind(run, other) != RECON_CASH; other++) continue;
        core_buf_put_u64(text, other < plan->n_members ? booktool_member_ref(run, other) : 0);
        booktool_put(text, ", match ");
    }
    core_buf_put_u64(text, match);
    booktool_put_line(text, ").");
}

static void put_removal_warning(core_buf_t *text, const booktool_run_t *run, size_t member) {
    if (booktool_member_note(run, member) != BOOKTOOL_NOTE_WARNED) return;
    booktool_put(text, "Warning: the payment link of invoice ");
    core_buf_put_u64(text, booktool_member_ref(run, member));
    booktool_put(text, " was not removed (reason ");
    core_buf_put_u64(text, booktool_member_code(run, member));
    booktool_put_line(text, ").");
}

static void put_dissolved(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, uint32_t match,
                          bool why_ok) {
    size_t member;
    booktool_put(text, "Dissolved match ");
    core_buf_put_u64(text, match);
    booktool_put_line(text, ".");
    for (member = 0; member < plan->n_members; member++) {
        booktool_put_money_line(text, run, booktool_member_kind(run, member), booktool_member_ref(run, member));
    }
    for (member = 0; member < plan->n_members; member++) {
        put_member_line(text, run, plan, member, run->ctx->members[member]);
    }
    for (member = 0; member < plan->n_members; member++) put_removed(text, run, plan, member, match);
    if (!why_ok) booktool_put_line(text, "Warning: the reason was not recorded completely.");
    for (member = 0; member < plan->n_members; member++) put_removal_warning(text, run, member);
}

bool booktool_unmatch(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    booktool_dissolving_t dissolving;
    booktool_plan_t plan;
    bool why_ok = true;
    size_t member;
    if (!booktool_matching(run, text) || !read_dissolving(run, args, &dissolving, text)) return false;
    load_members(run, &plan, dissolving.match);
    if (!refused_before(text, run, &plan, dissolving.match)) return false;
    if (!dissolve(run, &dissolving, &plan, text, &why_ok)) return false;
    for (member = 0; member < plan.n_members; member++) {
        if (booktool_member_kind(run, member) == RECON_INVOICE) unlink_invoice(run, &plan, member, dissolving.match);
    }
    put_dissolved(text, run, &plan, dissolving.match, why_ok);
    return true;
}
