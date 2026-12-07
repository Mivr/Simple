#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/tests/recon_world.h"

enum { OPERATIONS = 400, CHECK_EVERY = 25, MODEL_CAP = OPERATIONS + 1, LINES = 8, ENTRIES = 6, INVOICES = 4 };
enum { REQUESTS = 2, KINDS = 5, PERCENT = 100, NEW_MATCH_PERCENT = 25, DISSOLVE_PERCENT = 12, WRONG_PERCENT = 8 };

typedef struct model_member {
    uint32_t match;
    uint32_t ref;
    int64_t amount;
    uint8_t kind;
} model_member;

typedef struct model_book {
    model_member members[MODEL_CAP];
    bool dissolved[MODEL_CAP];
    int32_t month[MODEL_CAP];
    uint32_t n_members;
    uint32_t n_matches;
    uint32_t random;
} model_book;

static model_book model;

static const int64_t line_amounts[LINES] = {-24580, 91240, -300, -48075, 50000, -1200, 700, -9999};
static const char *const line_days[LINES] = {"2026-10-02", "2026-10-04", "2026-10-09", "2026-10-15",
                                               "2026-10-30", "2026-11-02", "2026-11-12", "2026-12-01"};
static const int32_t entry_amounts[ENTRIES] = {3250, 20000, 450, 8000, 120, 6000};
static const int32_t invoice_amounts[INVOICES] = {24580, 60000, 1500, 48075};

static uint32_t next_random(void) {
    uint32_t value = model.random;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    model.random = value;
    return value;
}

static uint32_t below(uint32_t limit) {
    return limit == 0 ? 0 : next_random() % limit;
}

static bool build_world(void) {
    world_setup();
    for (uint32_t position = 0; position < LINES; position++) {
        uint8_t account = position == 3 ? WORLD_LEVA : WORLD_MAIN;
        if (world_line(account, line_days[position], line_amounts[position]) != position + 1u) return false;
    }
    for (uint32_t position = 0; position < ENTRIES; position++) {
        uint8_t direction = position % 2u == 0 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN;
        world_cash(position < 4 ? "2026-10-10" : "2026-11-10", direction, entry_amounts[position]);
    }
    world_invoice(INVOICES_KIND_INVOICE, invoice_amounts[0], WORLD_EUR);
    world_invoice(INVOICES_KIND_INVOICE, invoice_amounts[1], WORLD_EUR);
    world_invoice(INVOICES_KIND_CREDIT_NOTE, invoice_amounts[2], WORLD_EUR);
    world_invoice(INVOICES_KIND_INVOICE, invoice_amounts[3], WORLD_BGN);
    recon_world_request(30000, MONEY_BANK_REQUESTED);
    recon_world_request(60000, MONEY_BANK_PAID);
    world_link(2, 2);
    return true;
}

static uint32_t subjects_of(uint8_t kind) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return LINES;
    case BOOKS_MEMBER_CASH: return ENTRIES;
    case BOOKS_MEMBER_INVOICE: return INVOICES;
    case BOOKS_MEMBER_REQUEST: return REQUESTS;
    default: return 0;
    }
}

static int64_t signed_bound(uint8_t kind, uint32_t ref) {
    const money_ledger_shared_record *entry = money_ledger_shared_entry(world_reads()->ledger, ref);
    switch (kind) {
    case BOOKS_MEMBER_LINE: return world_line_facts(ref).has_euro != 0 ? world_line_facts(ref).euro_cents : 0;
    case BOOKS_MEMBER_CASH: return entry->direction == LEDGER_SHARED_OUT ? -(int64_t)entry->amount_cents : entry->amount_cents;
    case BOOKS_MEMBER_INVOICE: return money_invoices_gross_cents(recon_world_invoices(), ref);
    case BOOKS_MEMBER_REQUEST: return ref == 2 ? 0 : money_bank_request_of(world_reads()->bank, ref)->amount_cents;
    default: return (int64_t)(below(5000) + 1u);
    }
}

static int64_t random_amount(uint8_t kind, uint32_t ref) {
    int64_t bound = signed_bound(kind, ref), magnitude = bound < 0 ? -bound : bound, amount;
    if (kind == BOOKS_MEMBER_REQUEST && bound == 0) return below(PERCENT) < WRONG_PERCENT ? 10 : 0;
    amount = (int64_t)below((uint32_t)magnitude + 2u);
    if (amount == 0) amount = 1;
    if (bound < 0) amount = -amount;
    if (below(PERCENT) < WRONG_PERCENT) amount = -amount;
    return amount;
}

static int32_t money_month(uint8_t kind, uint32_t ref) {
    if (kind == BOOKS_MEMBER_LINE) return eutime_month_first(world_line_facts(ref).booked_day);
    return eutime_month_first(money_ledger_shared_entry(world_reads()->ledger, ref)->night);
}

static void remember(const books_recon_member_added *member) {
    uint32_t match = member->match;
    model_member *kept = &model.members[model.n_members++];
    if (match == 0) {
        match = ++model.n_matches;
        model.month[match] = money_month(member->kind, member->ref);
    }
    kept->match = match;
    kept->ref = member->ref;
    kept->amount = member->amount_cents;
    kept->kind = member->kind;
}

static void try_add(void) {
    uint32_t match = below(PERCENT) < NEW_MATCH_PERCENT ? 0 : below(model.n_matches) + 1u;
    uint8_t kind = (uint8_t)(below(KINDS) + 1u);
    uint32_t ref = kind == BOOKS_MEMBER_REASON ? 0 : below(subjects_of(kind)) + 1u;
    books_recon_member_added member = world_member(match, kind, ref, random_amount(kind, ref));
    if (kind == BOOKS_MEMBER_REASON) {
        member = world_reason(match, below(2) == 0 ? BOOKS_REASON_FEE : BOOKS_REASON_OWNER, member.amount_cents);
        member.amount_cents = below(2) == 0 ? member.amount_cents : -member.amount_cents;
    }
    if (world_add(&member) == WORLD_ACCEPTED && model.n_members < MODEL_CAP) remember(&member);
}

static void try_dissolve(void) {
    uint32_t match = below(model.n_matches + 1u) + 1u;
    if (world_dissolve(match, "Random") == WORLD_ACCEPTED) model.dissolved[match] = true;
}

static int64_t match_sum(uint32_t match) {
    int64_t sum = 0;
    for (uint32_t position = 0; position < model.n_members; position++) {
        if (model.members[position].match == match) sum += model.members[position].amount;
    }
    return sum;
}

static bool live_unbalanced(uint32_t match) {
    return !model.dissolved[match] && match_sum(match) != 0;
}

static void subject_state(uint8_t kind, uint32_t ref, int64_t *allocated, uint32_t *unbalanced) {
    *allocated = 0;
    *unbalanced = 0;
    for (uint32_t position = 0; position < model.n_members; position++) {
        const model_member *member = &model.members[position];
        if (member->kind != kind || member->ref != ref || model.dissolved[member->match]) continue;
        *allocated += member->amount;
        if (match_sum(member->match) != 0) *unbalanced += 1u;
    }
}

static uint8_t slice_unbalanced(uint8_t kind, uint32_t ref) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return world_book()->line_unbalanced[ref - 1u];
    case BOOKS_MEMBER_CASH: return world_book()->cash_unbalanced[ref - 1u];
    case BOOKS_MEMBER_INVOICE: return world_book()->invoice_unbalanced[ref - 1u];
    default: return world_book()->request_unbalanced[ref - 1u];
    }
}

static int64_t slice_allocated(uint8_t kind, uint32_t ref) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return recon_line_allocated(world_book(), ref);
    case BOOKS_MEMBER_CASH: return recon_cash_allocated(world_book(), ref);
    case BOOKS_MEMBER_INVOICE: return recon_invoice_allocated(world_book(), ref);
    default: return recon_request_allocated(world_book(), ref);
    }
}

static bool subject_agrees(uint8_t kind, uint32_t ref) {
    int64_t allocated, bound = signed_bound(kind, ref), magnitude = bound < 0 ? -bound : bound;
    uint32_t unbalanced;
    bool matched;
    subject_state(kind, ref, &allocated, &unbalanced);
    if (allocated != slice_allocated(kind, ref) || unbalanced != slice_unbalanced(kind, ref)) return false;
    if (allocated > magnitude || allocated < -magnitude) return false;
    matched = allocated == bound && unbalanced == 0;
    if (kind == BOOKS_MEMBER_LINE) {
        recon_line facts = world_line_facts(ref);
        return matched == recon_line_matched(world_book(), &facts);
    }
    if (kind == BOOKS_MEMBER_CASH) return matched == recon_cash_matched(world_book(), world_reads()->ledger, ref);
    return true;
}

static bool months_agree(void) {
    uint32_t october = 0, november = 0;
    for (uint32_t match = 1; match <= model.n_matches; match++) {
        if (!live_unbalanced(match)) continue;
        if (model.month[match] == recon_world_day("2026-10-01")) october++;
        if (model.month[match] == recon_world_day("2026-11-01")) november++;
    }
    return october == recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")) &&
           november == recon_month_unbalanced(world_book(), recon_world_day("2026-11-01"));
}

static bool model_agrees(void) {
    if (model.n_matches != world_book()->n_matches || model.n_members != world_book()->n_members) return false;
    for (uint8_t kind = BOOKS_MEMBER_LINE; kind <= BOOKS_MEMBER_REQUEST; kind++) {
        for (uint32_t ref = 1; ref <= subjects_of(kind); ref++) {
            if (!subject_agrees(kind, ref)) return false;
        }
    }
    return months_agree();
}

static void run_seed(ctest_t *test, uint32_t seed) {
    memset(&model, 0, sizeof model);
    model.random = seed;
    CHECK(test, build_world());
    for (uint32_t operation = 1; operation <= OPERATIONS; operation++) {
        if (below(PERCENT) < DISSOLVE_PERCENT) {
            try_dissolve();
        } else {
            try_add();
        }
        if (operation % CHECK_EVERY == 0) CHECK(test, model_agrees());
    }
    CHECK(test, model.n_members > 20);
}

static void t_random_adds_and_dissolves_agree_with_a_model_first_seed(ctest_t *test) {
    run_seed(test, 0x9E3779B9u);
}

static void t_random_adds_and_dissolves_agree_with_a_model_second_seed(ctest_t *test) {
    run_seed(test, 0x2545F491u);
}

static void t_random_adds_and_dissolves_agree_with_a_model_third_seed(ctest_t *test) {
    run_seed(test, 0x00C0FFEEu);
}

CTEST_SUITE("recon_model",
    {"random_adds_and_dissolves_agree_with_a_model_first_seed",
     t_random_adds_and_dissolves_agree_with_a_model_first_seed},
    {"random_adds_and_dissolves_agree_with_a_model_second_seed",
     t_random_adds_and_dissolves_agree_with_a_model_second_seed},
    {"random_adds_and_dissolves_agree_with_a_model_third_seed",
     t_random_adds_and_dissolves_agree_with_a_model_third_seed})
