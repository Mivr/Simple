#include <string.h>

#include "systems/club/books/booktool/src/booktool_match.h"

enum {
    REF_BITS = 16,
    REF_MASK = 0xFFFF,
    KIND_MASK = 0x7,
    NOTE_SHIFT = 19,
    NOTE_MASK = 0x7,
    CODE_SHIFT = 24,
    CODE_MASK = 0xFF
};

_Static_assert(BANKBOOK_LINES_CAP <= REF_MASK && INVOICES_CAP <= REF_MASK, "a member's id fits its word");
_Static_assert(RECON_REASON <= KIND_MASK && BOOKTOOL_NOTE_REMOVED <= NOTE_MASK, "a member's kind and note fit");
_Static_assert(BOOKTOOL_PLAN_MAX <= BOOKTOOL_PAGE_LINES, "every member of a plan has a word in the context");

void booktool_plan_reset(booktool_plan_t *plan) {
    memset(plan, 0, sizeof *plan);
}

bool booktool_plan_add(const booktool_run_t *run, booktool_plan_t *plan, uint8_t kind, uint32_t ref) {
    if (plan->n_members >= BOOKTOOL_PLAN_MAX) return false;
    run->ctx->lines[plan->n_members] = (uint32_t)kind << REF_BITS | (ref & REF_MASK);
    plan->n_members++;
    return true;
}

uint8_t booktool_member_kind(const booktool_run_t *run, size_t member) {
    return (uint8_t)(run->ctx->lines[member] >> REF_BITS & KIND_MASK);
}

uint32_t booktool_member_ref(const booktool_run_t *run, size_t member) {
    return run->ctx->lines[member] & REF_MASK;
}

void booktool_member_mark(const booktool_run_t *run, size_t member, uint8_t note, uint8_t code) {
    uint32_t kept = run->ctx->lines[member] & ((1u << NOTE_SHIFT) - 1u);
    run->ctx->lines[member] = kept | (uint32_t)(note & NOTE_MASK) << NOTE_SHIFT | (uint32_t)code << CODE_SHIFT;
}

uint8_t booktool_member_note(const booktool_run_t *run, size_t member) {
    return (uint8_t)(run->ctx->lines[member] >> NOTE_SHIFT & NOTE_MASK);
}

uint8_t booktool_member_code(const booktool_run_t *run, size_t member) {
    return (uint8_t)(run->ctx->lines[member] >> CODE_SHIFT & CODE_MASK);
}

bool booktool_is_money(uint8_t kind) {
    return kind == RECON_LINE || kind == RECON_CASH;
}

int32_t booktool_money_day(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    const bankbook_line_t *line;
    const ledger_record_t *entry;
    if (kind == RECON_LINE) {
        line = bankbook_line(run->book, ref);
        return line == NULL ? 0 : line->booked_day;
    }
    entry = kind == RECON_CASH && run->ledger != NULL ? ledger_entry(run->ledger, ref) : NULL;
    return entry == NULL ? 0 : entry->night;
}

int64_t booktool_magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

int64_t booktool_line_euro(const booktool_run_t *run, uint32_t line) {
    int64_t euro = 0;
    if (!bankbook_line_euro(run->book, line, &euro)) return 0;
    return euro;
}

int64_t booktool_cash_signed(const booktool_run_t *run, uint32_t entry) {
    const ledger_record_t *record = run->ledger == NULL ? NULL : ledger_entry(run->ledger, entry);
    if (record == NULL) return 0;
    if (record->direction == LEDGER_IN) return record->amount_cents;
    return record->direction == LEDGER_OUT ? -(int64_t)record->amount_cents : 0;
}

static int64_t request_open(const booktool_run_t *run, uint32_t request) {
    const payreq_record_t *record = run->requests == NULL ? NULL : payreq_get(run->requests, request);
    uint32_t invoice = 0;
    if (record == NULL || invoices_of_request(run->invoices, request, &invoice, 1) != 0) return 0;
    return record->amount_cents - recon_request_allocated(run->recon, request);
}

int64_t booktool_open(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    switch (kind) {
    case RECON_LINE: return booktool_line_euro(run, ref) - recon_line_allocated(run->recon, ref);
    case RECON_CASH: return booktool_cash_signed(run, ref) - recon_cash_allocated(run->recon, ref);
    case RECON_INVOICE:
        return invoices_gross_cents(run->invoices, ref) - recon_invoice_allocated(run->recon, ref);
    case RECON_REQUEST: return request_open(run, ref);
    default: return 0;
    }
}

int64_t booktool_reason_sign(uint8_t reason) {
    switch (reason) {
    case RECON_REASON_FEE:
    case RECON_REASON_SALARY:
    case RECON_REASON_CONTRIBUTIONS:
    case RECON_REASON_OTHER_TAX:
    case RECON_REASON_UNDOCUMENTED: return 1;
    case RECON_REASON_CARD_INCOME: return -1;
    default: return 0;
    }
}

static size_t put_key(char *key, size_t cap, uint8_t kind, uint32_t ref) {
    static const char *const prefixes[] = {"", "line:", "cash:", "invoice:", "request:", "reason"};
    core_buf_t written;
    if (kind == 0 || kind > RECON_REASON || !core_buf_init(&written, key, cap)) return 0;
    booktool_put(&written, prefixes[kind]);
    if (kind != RECON_REASON) core_buf_put_u64(&written, ref);
    return core_buf_overflow(&written) ? 0 : core_buf_len(&written);
}

bool booktool_given(const booktool_plan_t *plan, uint8_t kind, uint32_t ref, int64_t *cents) {
    char key[BOOKTOOL_KEY_BYTES];
    size_t length = put_key(key, sizeof key, kind, ref);
    const json_value_t *value;
    if (plan->amounts == NULL || length == 0) return false;
    value = json_obj_get(plan->amounts, (core_str_t){key, length});
    return value != NULL && booktool_cents(value, (int64_t)BOOKTOOL_ALLOCATION_UNITS * BOOKTOOL_CENTS_PER_UNIT, cents);
}

static int64_t signed_like(int64_t open, int64_t given) {
    return open < 0 ? -given : given;
}

static int64_t member_allocation(const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    uint8_t kind = booktool_member_kind(run, member);
    uint32_t ref = booktool_member_ref(run, member);
    int64_t given = 0, open;
    if (kind == RECON_REASON) return 0;
    open = booktool_open(run, kind, ref);
    if (kind == RECON_REQUEST && open == 0) return 0;
    if (!booktool_given(plan, kind, ref, &given)) return open;
    if (kind == RECON_INVOICE) return signed_like(invoices_gross_cents(run->invoices, ref), given);
    if (kind == RECON_LINE) return signed_like(booktool_line_euro(run, ref), given);
    if (kind == RECON_CASH) return signed_like(booktool_cash_signed(run, ref), given);
    return given;
}

static int64_t others_sum(const booktool_run_t *run, const booktool_plan_t *plan) {
    int64_t sum = 0;
    size_t member;
    for (member = 0; member < plan->n_members; member++) sum += member_allocation(run, plan, member);
    return sum;
}

static int64_t reason_allocation(const booktool_run_t *run, const booktool_plan_t *plan) {
    int64_t given = 0, balance = -others_sum(run, plan), sign = booktool_reason_sign(plan->why.reason);
    if (!booktool_given(plan, RECON_REASON, 0, &given)) return balance;
    if (sign == 0) sign = balance < 0 ? -1 : 1;
    return sign * given;
}

int64_t booktool_allocation(const booktool_run_t *run, const booktool_plan_t *plan, size_t member) {
    if (booktool_member_kind(run, member) == RECON_REASON) return reason_allocation(run, plan);
    return member_allocation(run, plan, member);
}

int64_t booktool_money_sum(const booktool_run_t *run, const booktool_plan_t *plan) {
    int64_t sum = 0;
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (booktool_is_money(booktool_member_kind(run, member))) sum += booktool_allocation(run, plan, member);
    }
    return sum;
}

int64_t booktool_explained_sum(const booktool_run_t *run, const booktool_plan_t *plan) {
    int64_t sum = 0;
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (!booktool_is_money(booktool_member_kind(run, member))) sum += booktool_allocation(run, plan, member);
    }
    return sum;
}

uint32_t booktool_first_match_of(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    uint32_t first = 0;
    if (run->recon == NULL || recon_matches_of(run->recon, kind, ref, &first, 1) == 0) return 0;
    return first;
}
