#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_model.h"

enum { ENTRY_SLOTS = 6144, NIGHTS_SLOTS = 1024, BUDGET = 24000, RESERVE = 128 };

typedef struct flow_sums {
    int64_t in_cents;
    int64_t out_cents;
    uint32_t in_entries;
    uint32_t out_entries;
    uint32_t voided;
    int64_t till_cents;
    uint32_t till_entries;
    int64_t cents[3][7][11];
    uint32_t entries[3][7][11];
} flow_sums;

typedef struct night_view {
    bool listed;
    bool imported;
    bool final;
    bool booked;
    int64_t pos_cents;
    int64_t booked_cents;
} night_view;

static char expected[MODEL_TEXT_BYTES];
static flow_sums total;
static const char *const kinds[] = {"", "income", "expense", "refund", "transfer", "correction", "opening"};
static const char *const categories[] = {"", "operations", "supplies", "materials", "delivery_handling", "supplier_delivery",
                                         "transport_waste", "staff_advance", "owner_transfer", "pass_through", "count_reconciliation"};
static const char *const weekdays[7] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

static void add_cell(const money_ledger_shared_record *record) {
    if (record->direction >= 3 || record->kind >= 7 || record->category >= 11) return;
    total.cents[record->direction][record->kind][record->category] += record->amount_cents;
    total.entries[record->direction][record->kind][record->category]++;
}

static void add_record(const money_ledger_shared_record *record) {
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) {
        total.voided++;
        return;
    }
    if (record->direction == LEDGER_SHARED_OUT) {
        total.out_cents += record->amount_cents;
        total.out_entries++;
    } else {
        total.in_cents += record->amount_cents;
        total.in_entries++;
    }
    if (record->kind == LEDGER_SHARED_KIND_INCOME && record->till != 0) {
        total.till_cents += record->amount_cents;
        total.till_entries++;
    }
    add_cell(record);
}

static void add_up(const model_state *state, const money_answered_cash_books *answered) {
    memset(&total, 0, sizeof total);
    for (uint32_t slot = 0; slot < model_entries(state->ledger); slot++) {
        const money_ledger_shared_record *record = &state->ledger->entries[slot];
        if (record->night >= answered->first_night && record->night <= answered->last_night) add_record(record);
    }
}

static size_t put_count(size_t used, uint64_t count, const char *one, const char *many) {
    return model_put(expected, used, "%llu %s", (unsigned long long)count, count == 1u ? one : many);
}

static size_t put_head(size_t used, const money_answered_cash_books *answered, const model_state *state) {
    int64_t nights = (int64_t)answered->last_night - answered->first_night + 1;
    int64_t opening = model_balance_after(state->ledger, (int64_t)answered->first_night - 1);
    int64_t closing = model_balance_after(state->ledger, answered->last_night);
    used = model_put(expected, used, "Cash ledger from ");
    used = view_cash_books_model_date(expected, used, answered->first_night);
    used = model_put(expected, used, " to ");
    used = view_cash_books_model_date(expected, used, answered->last_night);
    used = put_count(model_put(expected, used, " ("), (uint64_t)nights, "night", "nights");
    used = model_put(expected, used, "). Amounts in EUR.\nBook balance before ");
    used = view_cash_books_model_date(expected, used, answered->first_night);
    used = model_put(expected, used, ": ");
    used = model_cents(expected, used, opening);
    used = model_put(expected, used, "; after ");
    used = view_cash_books_model_date(expected, used, answered->last_night);
    used = model_put(expected, used, ": ");
    used = model_cents(expected, used, closing);
    used = model_put(expected, used, "; change %s", closing - opening < 0 ? "" : "+");
    used = model_cents(expected, used, closing - opening);
    return model_put(expected, used, ".\n");
}

static size_t put_flows(size_t used) {
    used = model_put(expected, used, "In ");
    used = model_cents(expected, used, total.in_cents);
    used = put_count(model_put(expected, used, " in "), total.in_entries, "entry", "entries");
    used = model_put(expected, used, "; out ");
    used = model_cents(expected, used, total.out_cents);
    used = put_count(model_put(expected, used, " in "), total.out_entries, "entry", "entries");
    if (total.voided > 0) used = put_count(model_put(expected, used, "; "), total.voided, "voided entry", "voided entries");
    if (total.voided > 0) used = model_put(expected, used, " not counted");
    return model_put(expected, used, ".\n");
}

static size_t put_cell(size_t used, unsigned direction, unsigned kind, unsigned category) {
    if (total.entries[direction][kind][category] == 0) return used;
    used = model_put(expected, used, "%s %s/%s ", direction == 1 ? "in" : "out", kinds[kind], categories[category]);
    used = model_cents(expected, used, total.cents[direction][kind][category]);
    used = put_count(model_put(expected, used, " ("), total.entries[direction][kind][category], "entry", "entries");
    return model_put(expected, used, ")\n");
}

static size_t put_cells(size_t used) {
    for (unsigned direction = 1; direction <= 2; direction++) {
        for (unsigned kind = 1; kind < 7; kind++) {
            for (unsigned category = 1; category < 11; category++) used = put_cell(used, direction, kind, category);
        }
    }
    return used;
}

typedef struct count_tally {
    uint32_t bands[4];
    uint32_t booked;
    uint32_t matched;
    int64_t sum;
} count_tally;

static void tally_slot(const model_state *state, uint32_t slot, count_tally *tally) {
    const money_ledger_shared_count *count = &state->ledger->counts[state->ledger->order[slot] - ENTRY_SLOTS];
    int64_t difference = (int64_t)count->counted_cents - model_balance_before(state->ledger, slot);
    uint64_t size = difference < 0 ? (uint64_t)-difference : (uint64_t)difference;
    tally->bands[size == 0 ? 0 : (size <= 1000 ? 1 : (size <= 5000 ? 2 : 3))]++;
    tally->sum += difference;
    tally->booked += count->correction_entry != 0 ? 1u : 0u;
    tally->matched++;
}

static count_tally tally_counts(const model_state *state, const money_answered_cash_books *answered) {
    count_tally tally = {{0, 0, 0, 0}, 0, 0, 0};
    for (uint32_t slot = 0; slot < model_lines(state->ledger); slot++) {
        uint16_t line = state->ledger->order[slot];
        int32_t night = model_line_night(state->ledger, line);
        if (line >= ENTRY_SLOTS && night >= answered->first_night && night <= answered->last_night) tally_slot(state, slot, &tally);
    }
    return tally;
}

static size_t put_counts(const model_state *state, const money_answered_cash_books *answered, size_t used) {
    count_tally tally = tally_counts(state, answered);
    if (tally.matched == 0) return model_put(expected, used, "Counts: none.\n");
    used = model_put(expected, used, "Counts: %u: exact %u, till change %u, recheck %u, real gap %u; differences sum %s", tally.matched,
                     tally.bands[0], tally.bands[1], tally.bands[2], tally.bands[3], tally.sum < 0 ? "" : "+");
    used = model_cents(expected, used, tally.sum);
    used = put_count(model_put(expected, used, "; "), tally.booked, "booked as a correction", "booked as corrections");
    return model_put(expected, used, ".\n");
}

static const money_sales_shared_night *night_record(const money_sales_shared_sales *sales, int64_t night) {
    uint32_t used = sales->n_nights < NIGHTS_SLOTS ? sales->n_nights : NIGHTS_SLOTS;
    for (uint32_t slot = 0; slot < used; slot++) {
        if (sales->nights[slot].night == night) return &sales->nights[slot];
    }
    return NULL;
}

static bool till_income(const money_ledger_shared_record *entry, int64_t night) {
    return entry->night == night && entry->kind == LEDGER_SHARED_KIND_INCOME && entry->till != 0 &&
           (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

static bool till_booked(const money_ledger_shared_ledger *ledger, int64_t night) {
    for (uint32_t slot = 0; slot < model_lines(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        if (line < ENTRY_SLOTS && till_income(&ledger->entries[line], night)) return true;
    }
    return false;
}

static int64_t till_cash(const money_ledger_shared_ledger *ledger, int64_t night) {
    int64_t cash = 0;
    for (uint32_t slot = 0; slot < model_entries(ledger); slot++) {
        if (till_income(&ledger->entries[slot], night)) cash += ledger->entries[slot].amount_cents;
    }
    return cash;
}

static bool night_final(const money_sales_shared_sales *sales, int64_t night) {
    if (night < MONEY_NIGHT_MIN || night > MONEY_NIGHT_MAX) return false;
    return sales->taken_up_to_utc >= eutime_night_start_utc((int32_t)night + 1, 7200);
}

static night_view view_of(const model_state *state, int64_t night) {
    const money_sales_shared_night *record = night_record(state->sales, night);
    bool receipts = record != NULL && record->source == MONEY_SOURCE_RECEIPTS;
    night_view figures = {0};
    figures.booked = till_booked(state->ledger, night);
    figures.booked_cents = till_cash(state->ledger, night);
    figures.listed = figures.booked || (receipts && record->cash_cents != 0);
    figures.imported = record != NULL && record->source == MONEY_SOURCE_TOTALS;
    figures.pos_cents = receipts ? record->cash_cents : 0;
    figures.final = !receipts || night_final(state->sales, night);
    return figures;
}

static size_t put_night(size_t used, int64_t night, const night_view *figures) {
    int64_t difference = figures->booked_cents - figures->pos_cents;
    used = view_cash_books_model_date(expected, used, night);
    used = model_put(expected, used, " %s", weekdays[((night % 7) + 7) % 7]);
    if (figures->imported) {
        used = model_put(expected, used, " | POS cash not known (imported night totals) | booked ");
        return model_put(expected, model_cents(expected, used, figures->booked_cents), "\n");
    }
    used = model_cents(expected, model_put(expected, used, " | POS cash "), figures->pos_cents);
    if (!figures->final) used = model_put(expected, used, ", not final");
    if (!figures->booked) return model_put(expected, used, " | booked none | not booked\n");
    used = model_cents(expected, model_put(expected, used, " | booked "), figures->booked_cents);
    used = model_put(expected, used, " | difference %s", difference < 0 ? "" : "+");
    return model_put(expected, model_cents(expected, used, difference), "\n");
}

typedef struct till_totals {
    uint32_t listed;
    uint32_t pos_nights;
    uint32_t not_booked;
    uint32_t reserved;
    int64_t pos_cents;
    int64_t booked_cents;
} till_totals;

static size_t put_closing(size_t used, const till_totals *sums) {
    int64_t difference = sums->booked_cents - sums->pos_cents;
    used = model_cents(expected, model_put(expected, used, "POS cash "), sums->pos_cents);
    used = put_count(model_put(expected, used, " on "), sums->pos_nights, "night", "nights");
    used = model_put(expected, used, sums->pos_nights == 1u ? "; till cash booked on that night " : "; till cash booked on those nights ");
    used = model_cents(expected, used, sums->booked_cents);
    used = model_put(expected, used, "; difference %s", difference < 0 ? "" : "+");
    used = model_cents(expected, used, difference);
    used = put_count(model_put(expected, used, "; "), sums->not_booked, "night", "nights");
    used = model_put(expected, used, " not booked");
    if (sums->listed != sums->pos_nights) {
        used = put_count(model_put(expected, used, "; "), sums->listed - sums->pos_nights, "night", "nights");
        used = model_put(expected, used, " of imported night totals left out");
    }
    return model_put(expected, used, ".\n");
}

static till_totals gather_till(const model_state *state, const money_answered_cash_books *answered) {
    till_totals sums = {0, 0, 0, 0, 0, 0};
    for (int64_t night = answered->first_night; night <= answered->last_night; night++) {
        night_view figures = view_of(state, night);
        if (!figures.listed) continue;
        sums.listed++;
        if (figures.imported) continue;
        sums.pos_nights++;
        sums.pos_cents += figures.pos_cents;
        sums.booked_cents += figures.booked_cents;
        sums.not_booked += figures.booked ? 0u : 1u;
    }
    return sums;
}

typedef struct till_page {
    size_t used;
    uint32_t shown;
} till_page;

static till_page put_nights(const model_state *state, const money_answered_cash_books *answered, size_t used, size_t limit) {
    till_page page = {used, 0};
    uint32_t index = 0;
    for (int64_t night = answered->first_night; night <= answered->last_night; night++) {
        night_view figures = view_of(state, night);
        size_t after;
        if (!figures.listed || index++ < answered->offset) continue;
        after = put_night(page.used, night, &figures);
        if (after > limit) break;
        page.used = after;
        page.shown++;
    }
    return page;
}

static size_t put_till(const model_state *state, const money_answered_cash_books *answered, size_t used) {
    till_totals sums = gather_till(state, answered);
    till_page page = {used, 0};
    size_t closing;
    if (sums.listed == 0) return used;
    used = model_put(expected, used, "Till cash against the POS receipts (cash paid on the night's receipts, refunds subtracted, tips "
                                     "recorded at the POS included):\n");
    closing = put_closing(used, &sums) - used;
    if (answered->offset < sums.listed) page = put_nights(state, answered, used, BUDGET - RESERVE - closing);
    else page.used = used;
    if ((uint64_t)answered->offset + page.shown < sums.listed) {
        uint64_t next = (uint64_t)answered->offset + page.shown;
        page.used = put_count(page.used, sums.listed - next, "more night", "more nights");
        page.used = model_put(expected, page.used, " not shown; call again with offset %llu to see them.\n", (unsigned long long)next);
    }
    return put_closing(page.used, &sums);
}

void model_check_summary(const model_state *state, const money_answered_cash_books *answered, core_str_t text) {
    size_t used;
    add_up(state, answered);
    used = put_head(0, answered, state);
    used = put_flows(used);
    used = put_cells(used);
    if (total.till_entries > 0) {
        used = model_cents(expected, model_put(expected, used, "Till cash booked: "), total.till_cents);
        used = put_count(model_put(expected, used, " in "), total.till_entries, "entry", "entries");
        used = model_put(expected, used, ".\n");
    }
    used = put_counts(state, answered, used);
    used = put_till(state, answered, used);
    view_cash_books_model_require(text.len == used && memcmp(text.ptr, expected, used) == 0);
}
