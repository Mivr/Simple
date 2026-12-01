#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_match.h"

static const char not_usable[] = " cannot take money (voided, not read, a proforma, no euro amount, or a cancelled request)";

void booktool_put_euro(core_buf_t *text, int64_t cents) {
    booktool_put_amount(text, cents);
    booktool_put(text, " EUR");
}

void booktool_put_item(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    static const char *const words[] = {"item ", "line ", "cash entry ", "invoice ", "request ", "reason "};
    (void)run;
    booktool_put(text, words[kind <= RECON_REASON ? kind : 0]);
    core_buf_put_u64(text, ref);
}

static void put_member(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    uint8_t kind = booktool_member_kind(run, member);
    if (kind != RECON_REASON) {
        booktool_put_item(text, run, kind, booktool_member_ref(run, member));
        return;
    }
    booktool_put(text, "reason ");
    core_buf_put_str(text, recon_reason_name(plan->why.reason));
}

static int32_t first_money_day(const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t kind = booktool_member_kind(run, member);
        if (booktool_is_money(kind)) return booktool_money_day(run, kind, booktool_member_ref(run, member));
    }
    return 0;
}

static int32_t member_day(const booktool_run_t *run, const booktool_plan_t *plan, const booktool_failure_t *failure) {
    const recon_match_t *match = failure->match == 0 ? NULL : recon_match(run->recon, failure->match);
    uint8_t kind = failure->member < plan->n_members ? booktool_member_kind(run, failure->member) : 0;
    if (booktool_is_money(kind)) return booktool_money_day(run, kind, booktool_member_ref(run, failure->member));
    if (match != NULL) return match->month_day;
    return first_money_day(run, plan);
}

static void put_closed(core_buf_t *text, int32_t day) {
    booktool_put_month(text, day);
    booktool_put(text, " is closed; reopen it first");
}

static void put_span(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                     const booktool_failure_t *failure) {
    const recon_match_t *match = failure->match == 0 ? NULL : recon_match(run->recon, failure->match);
    put_member(text, run, plan, failure->member);
    booktool_put(text, " is of ");
    booktool_put_month(text, member_day(run, plan, failure));
    booktool_put(text, ", not of the match's month ");
    booktool_put_month(text, match != NULL ? match->month_day : first_money_day(run, plan));
    booktool_put(text, " or the next");
}

static void put_over(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    put_member(text, run, plan, member);
    booktool_put(text, " has only ");
    booktool_put_euro(text, booktool_magnitude(booktool_open(run, booktool_member_kind(run, member),
                                                             booktool_member_ref(run, member))));
    booktool_put(text, " open");
}

static void put_unbalanced(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan) {
    int64_t money = booktool_money_sum(run, plan), explained = booktool_explained_sum(run, plan);
    booktool_put(text, "the match does not balance: money ");
    booktool_put_euro(text, money);
    booktool_put(text, ", explained ");
    booktool_put_euro(text, explained);
    booktool_put(text, ", difference ");
    booktool_put_euro(text, money + explained);
    booktool_put(text, ". Give amounts, add a reason, or add the missing item");
}

static void put_needs(core_buf_t *text, const booktool_plan_t *plan, const char *what) {
    booktool_put(text, "reason ");
    core_buf_put_str(text, recon_reason_name(plan->why.reason));
    booktool_put(text, what);
}

static void put_held(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    put_member(text, run, plan, member);
    booktool_put(text, " is already matched (match ");
    core_buf_put_u64(text, booktool_first_match_of(run, booktool_member_kind(run, member),
                                                   booktool_member_ref(run, member)));
    core_buf_put_char(text, ')');
}

static void put_unusable(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    put_member(text, run, plan, member);
    if (booktool_member_kind(run, member) == RECON_INVOICE) {
        booktool_put(text, " cannot take money (not read, a proforma, or no euro amount)");
        return;
    }
    booktool_put(text, not_usable);
}

static void put_incomplete(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                           uint32_t match) {
    const recon_match_t *record = recon_match(run->recon, match);
    booktool_put(text, "match ");
    core_buf_put_u64(text, match);
    booktool_put(text, " holds ");
    core_buf_put_u64(text, record == NULL ? 0 : record->n_members);
    booktool_put(text, " of ");
    core_buf_put_u64(text, plan->n_members);
    booktool_put(text, " members and does not balance; dissolve it with unmatch and match again");
}

static bool put_member_words(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                             const booktool_failure_t *failure) {
    switch (failure->kind) {
    case BOOKTOOL_FAIL_HELD: put_held(text, run, plan, failure->member); return true;
    case BOOKTOOL_FAIL_VOIDED:
        put_member(text, run, plan, failure->member);
        booktool_put(text, " is voided");
        return true;
    case BOOKTOOL_FAIL_UNUSABLE: put_unusable(text, run, plan, failure->member); return true;
    case BOOKTOOL_FAIL_CANCELLED:
        put_member(text, run, plan, failure->member);
        booktool_put(text, " is cancelled");
        return true;
    case BOOKTOOL_FAIL_OVER: put_over(text, run, plan, failure->member); return true;
    case BOOKTOOL_FAIL_SIGN:
        put_member(text, run, plan, failure->member);
        booktool_put(text, " has the wrong sign for this match");
        return true;
    default: return false;
    }
}

static bool put_plan_words(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                           const booktool_failure_t *failure) {
    switch (failure->kind) {
    case BOOKTOOL_FAIL_CLOSED: put_closed(text, member_day(run, plan, failure)); return true;
    case BOOKTOOL_FAIL_SPAN: put_span(text, run, plan, failure); return true;
    case BOOKTOOL_FAIL_UNBALANCED: put_unbalanced(text, run, plan); return true;
    case BOOKTOOL_FAIL_NIGHT: put_needs(text, plan, " needs night"); return true;
    case BOOKTOOL_FAIL_PAYEE: put_needs(text, plan, " needs payee"); return true;
    case BOOKTOOL_FAIL_NOTE: put_needs(text, plan, " needs note"); return true;
    case BOOKTOOL_FAIL_NOTHING_TO_BALANCE: put_needs(text, plan, " has nothing to balance"); return true;
    case BOOKTOOL_FAIL_INCOMPLETE: put_incomplete(text, run, plan, failure->match); return true;
    default: return false;
    }
}

void booktool_put_failure(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                          const booktool_failure_t *failure) {
    if (put_member_words(text, run, plan, failure) || put_plan_words(text, run, plan, failure)) return;
    if (failure->kind == BOOKTOOL_FAIL_REJECTED) {
        booktool_put_recon_words(text, run, plan, failure);
        return;
    }
    booktool_put(text, "the change could not be recorded");
}

bool booktool_refuse_failure(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                             const booktool_failure_t *failure) {
    size_t start;
    if (failure->kind == BOOKTOOL_FAIL_NOT_RECORDED) return booktool_not_recorded(text, "matched");
    if (failure->kind == BOOKTOOL_FAIL_INCOMPLETE) {
        booktool_put(text, "Not matched completely: ");
        booktool_put_failure(text, run, plan, failure);
        return booktool_fail(text, ".");
    }
    booktool_put(text, "Refused: ");
    start = core_buf_len(text);
    booktool_put_failure(text, run, plan, failure);
    if (failure->kind == BOOKTOOL_FAIL_UNBALANCED) return booktool_fail(text, ". Nothing changed.");
    return booktool_close_refusal(text, start);
}

static void put_match_words(core_buf_t *text, const booktool_failure_t *failure, const char *after) {
    booktool_put(text, "match ");
    core_buf_put_u64(text, failure->match);
    booktool_put(text, after);
}

static bool put_fixed_recon(core_buf_t *text, uint8_t reason) {
    switch (reason) {
    case RECON_REJECT_BAD_FIELD: booktool_put(text, "the match is not valid (a field outside its limits)"); return true;
    case RECON_REJECT_FULL:
        booktool_put(text, "the matches are full (16384 matches, 40960 items, or 255 matches on one item)");
        return true;
    case RECON_REJECT_TEXTS_FULL: booktool_put(text, "the text store of the matches is full"); return true;
    case RECON_REJECT_TEXT_ORDER: booktool_put(text, "a text part came out of order"); return true;
    case RECON_REJECT_TEXT_DONE: booktool_put(text, "the text is already complete with other content"); return true;
    case RECON_REJECT_NO_MONEY: booktool_put(text, "a match starts with a bank line or a cash entry"); return true;
    default: return false;
    }
}

static void put_unknown(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                        const booktool_failure_t *failure) {
    booktool_put(text, "match ");
    core_buf_put_u64(text, failure->match);
    if (failure->member < plan->n_members) {
        booktool_put(text, " or ");
        put_member(text, run, plan, failure->member);
    }
    booktool_put(text, " is not known");
}

static bool put_matched_recon(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                              const booktool_failure_t *failure) {
    switch (failure->reason) {
    case RECON_REJECT_UNKNOWN: put_unknown(text, run, plan, failure); return true;
    case RECON_REJECT_DISSOLVED: put_match_words(text, failure, " is dissolved"); return true;
    case RECON_REJECT_MATCH_FULL: put_match_words(text, failure, " already holds 32 items"); return true;
    case RECON_REJECT_CLOSED: put_closed(text, member_day(run, plan, failure)); return true;
    case RECON_REJECT_SPAN: put_span(text, run, plan, failure); return true;
    default: return false;
    }
}

static bool put_item_recon(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                           const booktool_failure_t *failure) {
    if (failure->member >= plan->n_members) return false;
    switch (failure->reason) {
    case RECON_REJECT_TWICE:
        put_member(text, run, plan, failure->member);
        booktool_put(text, " is already in match ");
        core_buf_put_u64(text, failure->match);
        return true;
    case RECON_REJECT_NOT_USABLE:
        put_member(text, run, plan, failure->member);
        booktool_put(text, not_usable);
        return true;
    case RECON_REJECT_SIGN:
        put_member(text, run, plan, failure->member);
        booktool_put(text, " has the wrong sign for this match");
        return true;
    case RECON_REJECT_OVER: put_over(text, run, plan, failure->member); return true;
    default: return false;
    }
}

void booktool_put_recon_words(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                              const booktool_failure_t *failure) {
    if (put_fixed_recon(text, failure->reason) || put_matched_recon(text, run, plan, failure)) return;
    if (put_item_recon(text, run, plan, failure)) return;
    booktool_put(text, "the change is not valid (reason ");
    core_buf_put_u64(text, failure->reason);
    core_buf_put_char(text, ')');
}
