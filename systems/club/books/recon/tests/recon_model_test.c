#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/recon/tests/rcfx.h"

enum { OPERATIONS = 400, CHECK_EVERY = 25, MODEL_CAP = OPERATIONS + 1, LINES = 8, ENTRIES = 6, INVOICES = 4 };
enum { REQUESTS = 2, KINDS = 5, PERCENT = 100, NEW_MATCH_PERCENT = 25, DISSOLVE_PERCENT = 12, WRONG_PERCENT = 8 };

typedef struct {
    uint32_t match;
    uint32_t ref;
    int64_t amount;
    uint8_t kind;
} model_member_t;

typedef struct {
    model_member_t members[MODEL_CAP];
    bool dissolved[MODEL_CAP];
    int32_t month[MODEL_CAP];
    uint32_t n_members;
    uint32_t n_matches;
    uint32_t random;
} model_t;

static rcfx_world_t g_world;
static model_t g_model;

static const int64_t k_lines[LINES] = {-24580, 91240, -300, -48075, 50000, -1200, 700, -9999};
static const char *const k_line_days[LINES] = {"2026-10-02", "2026-10-04", "2026-10-09", "2026-10-15",
                                               "2026-10-30", "2026-11-02", "2026-11-12", "2026-12-01"};
static const int32_t k_entries[ENTRIES] = {3250, 20000, 450, 8000, 120, 6000};
static const int32_t k_invoices[INVOICES] = {24580, 60000, 1500, 48075};

static uint32_t next_random(void) {
    uint32_t value = g_model.random;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    g_model.random = value;
    return value;
}

static uint32_t below(uint32_t limit) {
    return limit == 0 ? 0 : next_random() % limit;
}

static bool build_world(void) {
    uint32_t position;
    if (!rcfx_setup(&g_world)) return false;
    for (position = 0; position < LINES; position++) {
        uint8_t account = position == 3 ? RCFX_LEVA : RCFX_MAIN;
        if (rcfx_line(&g_world, account, k_line_days[position], k_lines[position]) != position + 1u) return false;
    }
    for (position = 0; position < ENTRIES; position++) {
        uint8_t direction = position % 2u == 0 ? LEDGER_OUT : LEDGER_IN;
        rcfx_cash(&g_world, position < 4 ? "2026-10-10" : "2026-11-10", direction, k_entries[position]);
    }
    rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, k_invoices[0], RCFX_EUR);
    rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, k_invoices[1], RCFX_EUR);
    rcfx_invoice(&g_world, INVOICES_KIND_CREDIT_NOTE, k_invoices[2], RCFX_EUR);
    rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, k_invoices[3], RCFX_BGN);
    rcfx_request(&g_world, 30000, PAYREQ_REQUESTED);
    rcfx_request(&g_world, 60000, PAYREQ_PAID);
    rcfx_link(&g_world, 2, 2);
    return true;
}

static uint32_t subjects_of(uint8_t kind) {
    switch (kind) {
    case RECON_LINE: return LINES;
    case RECON_CASH: return ENTRIES;
    case RECON_INVOICE: return INVOICES;
    case RECON_REQUEST: return REQUESTS;
    default: return 0;
    }
}

static int64_t signed_bound(uint8_t kind, uint32_t ref) {
    int64_t euro = 0;
    const ledger_record_t *entry = ledger_entry(&g_world.ledger, ref);
    switch (kind) {
    case RECON_LINE: return bankbook_line_euro(&g_world.book, ref, &euro) ? euro : 0;
    case RECON_CASH: return entry->direction == LEDGER_OUT ? -(int64_t)entry->amount_cents : entry->amount_cents;
    case RECON_INVOICE: return invoices_gross_cents(&g_world.invoices, ref);
    case RECON_REQUEST: return ref == 2 ? 0 : payreq_get(&g_world.payreq, ref)->amount_cents;
    default: return (int64_t)(below(5000) + 1u);
    }
}

static int64_t random_amount(uint8_t kind, uint32_t ref) {
    int64_t bound = signed_bound(kind, ref), magnitude = bound < 0 ? -bound : bound, amount;
    if (kind == RECON_REQUEST && bound == 0) return below(PERCENT) < WRONG_PERCENT ? 10 : 0;
    amount = (int64_t)below((uint32_t)magnitude + 2u);
    if (amount == 0) amount = 1;
    if (bound < 0) amount = -amount;
    if (below(PERCENT) < WRONG_PERCENT) amount = -amount;
    return amount;
}

static int32_t money_month(uint8_t kind, uint32_t ref) {
    if (kind == RECON_LINE) return eutime_month_first(bankbook_line(&g_world.book, ref)->booked_day);
    return eutime_month_first(ledger_entry(&g_world.ledger, ref)->night);
}

static void remember(const recon_member_t *member) {
    uint32_t match = member->match;
    model_member_t *kept = &g_model.members[g_model.n_members++];
    if (match == 0) {
        match = ++g_model.n_matches;
        g_model.month[match] = money_month(member->kind, member->ref);
    }
    kept->match = match;
    kept->ref = member->ref;
    kept->amount = member->amount_cents;
    kept->kind = member->kind;
}

static void try_add(void) {
    uint32_t match = below(PERCENT) < NEW_MATCH_PERCENT ? 0 : below(g_model.n_matches) + 1u;
    uint8_t kind = (uint8_t)(below(KINDS) + 1u);
    uint32_t ref = kind == RECON_REASON ? 0 : below(subjects_of(kind)) + 1u;
    recon_member_t member = rcfx_member(match, kind, ref, random_amount(kind, ref));
    if (kind == RECON_REASON) {
        member = rcfx_reason(match, below(2) == 0 ? RECON_REASON_FEE : RECON_REASON_OWNER, member.amount_cents);
        member.amount_cents = below(2) == 0 ? member.amount_cents : -member.amount_cents;
    }
    if (rcfx_add(&g_world, &member) == RCFX_ACCEPTED && g_model.n_members < MODEL_CAP) remember(&member);
}

static void try_dissolve(void) {
    uint32_t match = below(g_model.n_matches + 1u) + 1u;
    if (rcfx_dissolve(&g_world, match, "Random") == RCFX_ACCEPTED) g_model.dissolved[match] = true;
}

static int64_t match_sum(uint32_t match) {
    uint32_t position;
    int64_t sum = 0;
    for (position = 0; position < g_model.n_members; position++) {
        if (g_model.members[position].match == match) sum += g_model.members[position].amount;
    }
    return sum;
}

static bool live_unbalanced(uint32_t match) {
    return !g_model.dissolved[match] && match_sum(match) != 0;
}

static void subject_state(uint8_t kind, uint32_t ref, int64_t *allocated, uint32_t *unbalanced) {
    uint32_t position;
    *allocated = 0;
    *unbalanced = 0;
    for (position = 0; position < g_model.n_members; position++) {
        const model_member_t *member = &g_model.members[position];
        if (member->kind != kind || member->ref != ref || g_model.dissolved[member->match]) continue;
        *allocated += member->amount;
        if (match_sum(member->match) != 0) *unbalanced += 1u;
    }
}

static uint8_t slice_unbalanced(uint8_t kind, uint32_t ref) {
    switch (kind) {
    case RECON_LINE: return g_world.recon.line_unbalanced[ref - 1u];
    case RECON_CASH: return g_world.recon.cash_unbalanced[ref - 1u];
    case RECON_INVOICE: return g_world.recon.invoice_unbalanced[ref - 1u];
    default: return g_world.recon.request_unbalanced[ref - 1u];
    }
}

static int64_t slice_allocated(uint8_t kind, uint32_t ref) {
    switch (kind) {
    case RECON_LINE: return recon_line_allocated(&g_world.recon, ref);
    case RECON_CASH: return recon_cash_allocated(&g_world.recon, ref);
    case RECON_INVOICE: return recon_invoice_allocated(&g_world.recon, ref);
    default: return recon_request_allocated(&g_world.recon, ref);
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
    if (kind == RECON_LINE) return matched == recon_line_matched(&g_world.recon, &g_world.book, ref);
    if (kind == RECON_CASH) return matched == recon_cash_matched(&g_world.recon, &g_world.ledger, ref);
    return true;
}

static bool months_agree(void) {
    uint32_t match, october = 0, november = 0;
    for (match = 1; match <= g_model.n_matches; match++) {
        if (!live_unbalanced(match)) continue;
        if (g_model.month[match] == rcfx_day("2026-10-01")) october++;
        if (g_model.month[match] == rcfx_day("2026-11-01")) november++;
    }
    return october == recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-01")) &&
           november == recon_month_unbalanced(&g_world.recon, rcfx_day("2026-11-01"));
}

static bool model_agrees(void) {
    uint8_t kind;
    uint32_t ref;
    if (g_model.n_matches != g_world.recon.n_matches || g_model.n_members != g_world.recon.n_members) return false;
    for (kind = RECON_LINE; kind <= RECON_REQUEST; kind++) {
        for (ref = 1; ref <= subjects_of(kind); ref++) {
            if (!subject_agrees(kind, ref)) return false;
        }
    }
    return months_agree();
}

static void run_seed(ctest_t *test, uint32_t seed) {
    uint32_t operation;
    memset(&g_model, 0, sizeof g_model);
    g_model.random = seed;
    CHECK(test, build_world());
    for (operation = 1; operation <= OPERATIONS; operation++) {
        if (below(PERCENT) < DISSOLVE_PERCENT) {
            try_dissolve();
        } else {
            try_add();
        }
        if (operation % CHECK_EVERY == 0) CHECK(test, model_agrees());
    }
    CHECK(test, g_model.n_members > 20);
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
