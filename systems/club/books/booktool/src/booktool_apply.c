#include <string.h>

#include "systems/club/books/booktool/src/booktool_match.h"

enum {
    REF_BITS = 14,
    REF_MASK = 0x3FFF,
    CODE_SHIFT = 14,
    CODE_MASK = 0x7,
    OTHER_SHIFT = 17,
    MADE_MATCH_MASK = 0x7FFF,
    MADE_NOTE_SHIFT = 15,
    MADE_MEMBER_SHIFT = 18,
    MADE_CODE_SHIFT = 23,
    FAILED_AUX_MASK = 0xFFFF,
    FAILED_MEMBER_SHIFT = 16,
    FAILED_KIND_SHIFT = 21,
    FIVE_BITS = 0x1F,
    THREE_BITS = 0x7,
    BYTE_MASK = 0xFF,
    SKIPPED = 0x1F
};

static const uint32_t FAILED_FLAG = 0x80000000u;

typedef enum {
    BOOKTOOL_APPLY_FEE,
    BOOKTOOL_APPLY_CARD_INCOME,
    BOOKTOOL_APPLY_COUNT_DIFFERENCE,
    BOOKTOOL_APPLY_LINE,
    BOOKTOOL_APPLY_CASH,
    BOOKTOOL_APPLY_REQUEST,
    BOOKTOOL_APPLY_LINKED,
    BOOKTOOL_APPLY_NONE
} booktool_apply_code_t;

typedef struct {
    size_t stored;
    size_t total;
    size_t processed;
    size_t made;
    size_t failed;
} booktool_applied_t;

_Static_assert(BANKBOOK_LINES_CAP - 1 <= REF_MASK && LEDGER_ENTRIES_CAP - 1 <= REF_MASK, "an applied id fits");
_Static_assert(RECON_MATCHES_CAP <= MADE_MATCH_MASK, "a made match id fits its outcome word");
_Static_assert(BOOKTOOL_FAIL_INCOMPLETE < SKIPPED && BOOKTOOL_PLAN_MAX <= FIVE_BITS + 1, "a failure fits its word");

static uint8_t code_of(const booktool_candidate_t *candidate) {
    switch (candidate->rule) {
    case 1: return candidate->transit ? BOOKTOOL_APPLY_NONE : BOOKTOOL_APPLY_LINE;
    case 2: return BOOKTOOL_APPLY_CASH;
    case 3: return BOOKTOOL_APPLY_FEE;
    case 4: return BOOKTOOL_APPLY_CARD_INCOME;
    case 5: return BOOKTOOL_APPLY_REQUEST;
    case 8: return BOOKTOOL_APPLY_LINKED;
    case 9: return candidate->reason == RECON_REASON_COUNT_DIFFERENCE ? BOOKTOOL_APPLY_COUNT_DIFFERENCE
                                                                       : BOOKTOOL_APPLY_NONE;
    default: return BOOKTOOL_APPLY_NONE;
    }
}

static bool encode(const booktool_item_t *item, uint32_t *word) {
    size_t position;
    for (position = 0; position < item->n_candidates; position++) {
        const booktool_candidate_t *candidate = &item->candidates[position];
        uint8_t code = code_of(candidate);
        uint32_t other = candidate->n_refs > 0 ? candidate->refs[0] - 1u : 0;
        if (!candidate->certain || code == BOOKTOOL_APPLY_NONE) continue;
        *word = ((item->item - 1u) & REF_MASK) | (uint32_t)code << CODE_SHIFT | (other & REF_MASK) << OTHER_SHIFT;
        return true;
    }
    return false;
}

static booktool_candidate_t reason_candidate(uint8_t rule, uint8_t reason) {
    booktool_candidate_t made;
    memset(&made, 0, sizeof made);
    made.rule = rule;
    made.kind = RECON_REASON;
    made.reason = reason;
    made.certain = true;
    return made;
}

static int32_t card_night(const booktool_run_t *run, uint32_t line) {
    const bankbook_line_t *held = bankbook_line(run->book, line);
    if (held == NULL) return 0;
    if ((held->flags & BANKBOOK_LINE_AGGREGATE) != 0 && held->value_day != 0) return held->value_day;
    return held->booked_day - 1;
}

static void decode(const booktool_run_t *run, uint32_t word, booktool_item_t *item) {
    static const uint8_t rules[] = {3, 4, 9, 1, 2, 5, 8};
    static const uint8_t kinds[] = {RECON_REASON, RECON_REASON, RECON_REASON, RECON_LINE, RECON_CASH, RECON_REQUEST,
                                    RECON_INVOICE};
    static const uint8_t reasons[] = {RECON_REASON_FEE, RECON_REASON_CARD_INCOME, RECON_REASON_COUNT_DIFFERENCE};
    uint8_t code = (uint8_t)(word >> CODE_SHIFT & CODE_MASK) % BOOKTOOL_APPLY_NONE;
    booktool_candidate_t *candidate = &item->candidates[0];
    item->item = (word & REF_MASK) + 1u;
    item->source = code == BOOKTOOL_APPLY_COUNT_DIFFERENCE || code == BOOKTOOL_APPLY_LINKED ? BOOKTOOL_FROM_CASH
                                                                                              : BOOKTOOL_FROM_BANK;
    item->n_candidates = 1;
    *candidate = reason_candidate(rules[code], code < BOOKTOOL_APPLY_LINE ? reasons[code] : 0);
    candidate->kind = kinds[code];
    if (code == BOOKTOOL_APPLY_CARD_INCOME) candidate->night = card_night(run, item->item);
    if (code < BOOKTOOL_APPLY_LINE || code == BOOKTOOL_APPLY_LINKED) return;
    candidate->refs[0] = (word >> OTHER_SHIFT & REF_MASK) + 1u;
    candidate->n_refs = 1;
}

static void collect_from(booktool_run_t *run, const booktool_range_t *range, booktool_applied_t *applied) {
    booktool_items_t items;
    booktool_item_t item;
    uint32_t word = 0;
    booktool_items_start(&items);
    while (booktool_next_item(run, range, &items, &item)) {
        if (!booktool_find_candidates(run, &item) || !encode(&item, &word)) continue;
        if (applied->stored < RECON_SUBJECT_MATCHES_MAX) run->ctx->matches[applied->stored++] = word;
        applied->total++;
    }
}

static bool held_since(const booktool_run_t *run, uint32_t start, uint8_t kind, uint32_t ref) {
    uint32_t match, index, walked;
    for (match = start + 1u; match <= run->recon->n_matches && match <= RECON_MATCHES_CAP; match++) {
        walked = 0;
        for (index = run->recon->matches[match - 1u].first;
             index != 0 && index <= RECON_MEMBERS_CAP && walked < RECON_MATCH_MEMBERS_MAX;
             index = run->recon->members[index - 1u].next) {
            const recon_member_rec_t *member = &run->recon->members[index - 1u];
            walked++;
            if (member->kind == kind && member->ref == ref && kind != RECON_REASON) return true;
        }
    }
    return false;
}

static bool taken(const booktool_run_t *run, const booktool_plan_t *plan, uint32_t start) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (held_since(run, start, booktool_member_kind(run, member), booktool_member_ref(run, member))) return true;
    }
    return false;
}

static uint32_t failed_word(const booktool_failure_t *failure) {
    uint32_t aux = failure->kind == BOOKTOOL_FAIL_REJECTED ? failure->reason : failure->match;
    return FAILED_FLAG | (aux & FAILED_AUX_MASK) | (uint32_t)(failure->member & FIVE_BITS) << FAILED_MEMBER_SHIFT |
           (uint32_t)(failure->kind & FIVE_BITS) << FAILED_KIND_SHIFT;
}

static uint32_t made_word(const booktool_run_t *run, const booktool_plan_t *plan, uint32_t match) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        uint8_t note = booktool_member_note(run, member);
        if (note == BOOKTOOL_NOTE_NONE) continue;
        return (match & MADE_MATCH_MASK) | (uint32_t)note << MADE_NOTE_SHIFT |
               (uint32_t)(member & FIVE_BITS) << MADE_MEMBER_SHIFT |
               (uint32_t)booktool_member_code(run, member) << MADE_CODE_SHIFT;
    }
    return match & MADE_MATCH_MASK;
}

static uint32_t apply_one(booktool_run_t *run, uint32_t word, uint32_t start) {
    booktool_item_t item;
    booktool_plan_t plan;
    booktool_failure_t failure;
    bool note_ok = true;
    decode(run, word, &item);
    if (!booktool_plan_candidate(run, &item, &item.candidates[0], &plan)) {
        return FAILED_FLAG | (uint32_t)BOOKTOOL_FAIL_NOT_RECORDED << FAILED_KIND_SHIFT;
    }
    if (taken(run, &plan, start)) return FAILED_FLAG | (uint32_t)SKIPPED << FAILED_KIND_SHIFT;
    failure = booktool_check(run, &plan);
    if (failure.kind == BOOKTOOL_FAIL_NONE) failure = booktool_commit(run, &plan, &note_ok);
    if (failure.kind != BOOKTOOL_FAIL_NONE) return failed_word(&failure);
    booktool_link(run, &plan, failure.match);
    return made_word(run, &plan, failure.match);
}

static uint8_t failed_kind(uint32_t outcome) {
    return (outcome & FAILED_FLAG) == 0 ? BOOKTOOL_FAIL_NONE : (uint8_t)(outcome >> FAILED_KIND_SHIFT & FIVE_BITS);
}

static void apply_all(booktool_run_t *run, booktool_applied_t *applied) {
    uint32_t start = run->recon->n_matches;
    size_t attempts = 0;
    for (applied->processed = 0; applied->processed < applied->stored && applied->processed < BOOKTOOL_KEPT_MAX &&
                                 attempts < BOOKTOOL_APPLY_MAX;
         applied->processed++) {
        uint32_t outcome = apply_one(run, run->ctx->matches[applied->processed], start);
        uint8_t kind = failed_kind(outcome);
        run->ctx->lines[BOOKTOOL_KEPT_AT + applied->processed] = outcome;
        if (kind == SKIPPED) continue;
        attempts++;
        if (kind == BOOKTOOL_FAIL_NONE) applied->made++;
        if (kind != BOOKTOOL_FAIL_NONE) applied->failed++;
    }
}

static const booktool_noun_t match_noun = {"match", "matches"};

static const booktool_noun_t bank_noun = {"bank line", "bank lines"};

static const booktool_noun_t cash_noun = {"cash entry", "cash entries"};

static const booktool_noun_t suggestion_noun = {"more certain suggestion", "more certain suggestions"};

static void put_member(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref,
                       const booktool_why_t *why) {
    booktool_why_t shown = *why;
    if (kind == RECON_REASON) {
        shown.payee = 0;
        booktool_put_why(text, run, &shown);
        return;
    }
    booktool_put(text, kind == RECON_CASH ? "cash " : "");
    if (kind != RECON_CASH) booktool_put_item(text, run, kind, ref);
    if (kind == RECON_CASH) core_buf_put_u64(text, ref);
    if (!booktool_is_money(kind)) return;
    core_buf_put_char(text, ' ');
    booktool_put_signed_money(text, run, kind, ref);
}

static void put_match_items(core_buf_t *text, const booktool_run_t *run, uint32_t match) {
    size_t count = recon_members(run->recon, match, run->ctx->members, RECON_MATCH_MEMBERS_MAX), position;
    for (position = 0; position < count; position++) {
        const recon_member_rec_t *member = run->ctx->members[position];
        booktool_why_t why = {member->reason, member->undocumented, member->night, 0, {NULL, 0}};
        if (position > 0) booktool_put(text, ", ");
        put_member(text, run, member->kind, member->ref, &why);
    }
}

static void put_plan_items(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (member > 0) booktool_put(text, ", ");
        put_member(text, run, booktool_member_kind(run, member), booktool_member_ref(run, member), &plan->why);
    }
}

static void rebuild(const booktool_run_t *run, size_t position, booktool_item_t *item, booktool_plan_t *plan) {
    decode(run, run->ctx->matches[position], item);
    (void)booktool_plan_candidate(run, item, &item->candidates[0], plan);
}

static void put_made(core_buf_t *text, const booktool_run_t *run, size_t position) {
    uint32_t outcome = run->ctx->lines[BOOKTOOL_KEPT_AT + position];
    booktool_item_t item;
    decode(run, run->ctx->matches[position], &item);
    booktool_put(text, "Match ");
    core_buf_put_u64(text, outcome & MADE_MATCH_MASK);
    booktool_put(text, ": ");
    put_match_items(text, run, outcome & MADE_MATCH_MASK);
    booktool_put(text, " (");
    booktool_put_rule(text, run, &item, &item.candidates[0]);
    booktool_put_line(text, ")");
}

static void put_not_made(core_buf_t *text, const booktool_run_t *run, size_t position) {
    uint32_t outcome = run->ctx->lines[BOOKTOOL_KEPT_AT + position];
    booktool_failure_t failure = {failed_kind(outcome), (uint8_t)(outcome >> FAILED_MEMBER_SHIFT & FIVE_BITS), 0, 0};
    booktool_item_t item;
    booktool_plan_t plan;
    if (failure.kind == BOOKTOOL_FAIL_REJECTED) failure.reason = (uint8_t)(outcome & BYTE_MASK);
    if (failure.kind != BOOKTOOL_FAIL_REJECTED) failure.match = outcome & FAILED_AUX_MASK;
    rebuild(run, position, &item, &plan);
    booktool_put(text, "Not made: ");
    put_plan_items(text, run, &plan);
    booktool_put(text, ": ");
    booktool_put_failure(text, run, &plan, &failure);
    booktool_put_line(text, ".");
}

static void put_noted(core_buf_t *text, const booktool_run_t *run, size_t position, bool warnings) {
    uint32_t outcome = run->ctx->lines[BOOKTOOL_KEPT_AT + position];
    uint8_t note = (uint8_t)(outcome >> MADE_NOTE_SHIFT & THREE_BITS);
    booktool_item_t item;
    booktool_plan_t plan;
    if (failed_kind(outcome) != BOOKTOOL_FAIL_NONE || note == BOOKTOOL_NOTE_NONE) return;
    rebuild(run, position, &item, &plan);
    booktool_member_mark(run, outcome >> MADE_MEMBER_SHIFT & FIVE_BITS, note, (uint8_t)(outcome >> MADE_CODE_SHIFT));
    if (warnings) {
        booktool_put_warnings(text, run, &plan);
    } else {
        booktool_put_notes(text, run, &plan);
    }
}

static void put_still_open(core_buf_t *text, const booktool_run_t *run, int32_t month) {
    recon_open_t open;
    memset(&open, 0, sizeof open);
    (void)recon_month_open_money(run->recon, run->book, run->ledger, month, &open);
    booktool_put(text, "Still unmatched in ");
    booktool_put_month(text, month);
    booktool_put(text, ": ");
    booktool_put_count(text, open.lines, bank_noun);
    booktool_put(text, ", ");
    booktool_put_euro(text, open.lines_cents);
    booktool_put(text, "; ");
    booktool_put_count(text, open.entries, cash_noun);
    booktool_put(text, ", ");
    booktool_put_euro(text, open.entries_cents);
    booktool_put_line(text, ".");
}

static void put_head(core_buf_t *text, const booktool_run_t *run, const booktool_range_t *range,
                     const booktool_applied_t *applied) {
    if (applied->total == 0) {
        booktool_put(text, "No certain suggestions for ");
        booktool_put_month(text, range->month);
        booktool_put_of_label(text, run, range->account);
        booktool_put_line(text, ".");
        return;
    }
    booktool_put(text, "Applied certain suggestions for ");
    booktool_put_month(text, range->month);
    booktool_put_of_label(text, run, range->account);
    booktool_put(text, ": ");
    booktool_put_count(text, applied->made, match_noun);
    booktool_put(text, " made, ");
    core_buf_put_u64(text, applied->failed);
    booktool_put_line(text, " not made.");
}

static void put_applied(core_buf_t *text, const booktool_run_t *run, const booktool_range_t *range,
                        const booktool_applied_t *applied) {
    size_t position;
    put_head(text, run, range, applied);
    for (position = 0; position < applied->processed; position++) {
        if (failed_kind(run->ctx->lines[BOOKTOOL_KEPT_AT + position]) == BOOKTOOL_FAIL_NONE) put_made(text, run, position);
    }
    for (position = 0; position < applied->processed; position++) {
        uint8_t kind = failed_kind(run->ctx->lines[BOOKTOOL_KEPT_AT + position]);
        if (kind != BOOKTOOL_FAIL_NONE && kind != SKIPPED) put_not_made(text, run, position);
    }
    for (position = 0; position < applied->processed; position++) put_noted(text, run, position, false);
    for (position = 0; position < applied->processed; position++) put_noted(text, run, position, true);
    put_still_open(text, run, range->month);
    if (applied->processed >= applied->total) return;
    booktool_put_count(text, applied->total - applied->processed, suggestion_noun);
    booktool_put_line(text, "; call again for the rest.");
}

static bool read_apply(const booktool_run_t *run, const json_value_t *args, booktool_range_t *range,
                       core_buf_t *text) {
    static const char *const names[] = {"month", "account"};
    if (!booktool_matching(run, text) || !booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    if (booktool_arg(args, "month") == NULL) return booktool_required("month", text);
    if (!booktool_read_range(run, args, range, text)) return false;
    if (run->months == NULL || !monthend_month_closed(run->months, range->month)) return true;
    booktool_put(text, "Refused: ");
    booktool_put_month(text, range->month);
    return booktool_fail(text, " is closed; reopen it first. Nothing changed.");
}

bool booktool_apply(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    booktool_range_t range;
    booktool_applied_t applied;
    memset(&applied, 0, sizeof applied);
    if (!read_apply(run, args, &range, text)) return false;
    collect_from(run, &range, &applied);
    if (range.account == 0) {
        range.source = BOOKTOOL_FROM_CASH;
        collect_from(run, &range, &applied);
    }
    apply_all(run, &applied);
    put_applied(text, run, &range, &applied);
    return true;
}
