#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"
#include "systems/club/money/ledger/tests/lgmodel.h"

enum {
    FIRST_NIGHT = 20800,
    NIGHTS = 24,
    STEPS = 2600,
    IMPORT_NIGHTS = 6,
    IMPORT_KEYS = 12,
    IMPORT_ROWS = IMPORT_NIGHTS * IMPORT_KEYS,
    DELIVERIES = IMPORT_ROWS * 2,
    VIEWS = 512
};

typedef struct {
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
} shape_t;

static const shape_t k_shapes[] = {
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_BAR},
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_BOTH},
    {LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_DOOR},
    {LEDGER_IN, LEDGER_KIND_CORRECTION, LEDGER_CATEGORY_COUNT_RECONCILIATION, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_PASS_THROUGH, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_TRANSPORT_WASTE, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_REFUND, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE},
    {LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_OWNER_TRANSFER, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_STAFF_ADVANCE, LEDGER_TILL_NONE},
    {LEDGER_OUT, LEDGER_KIND_CORRECTION, LEDGER_CATEGORY_COUNT_RECONCILIATION, LEDGER_TILL_NONE},
};

enum { SHAPES = sizeof k_shapes / sizeof k_shapes[0] };

static lgfx_store_t g_store;
static lgm_t g_model;
static ledger_view_t g_views[VIEWS];
static ledger_totals_t g_totals;
static ledger_entry_t g_rows[IMPORT_ROWS];
static bool g_row_done[IMPORT_ROWS];
static uint16_t g_deliveries[DELIVERIES];
static uint64_t g_random;
static unsigned g_step;
static unsigned g_mismatches;

static uint32_t next_random(uint32_t below) {
    g_random ^= g_random << 13;
    g_random ^= g_random >> 7;
    g_random ^= g_random << 17;
    return below == 0 ? 0 : (uint32_t)(g_random % below);
}

static void expect(bool holds) {
    if (!holds) g_mismatches++;
}

static int32_t today(void) {
    return FIRST_NIGHT + (int32_t)(g_step * NIGHTS / STEPS);
}

static int32_t recent_night(void) {
    int32_t night = today() - (int32_t)next_random(4);
    return night < FIRST_NIGHT ? FIRST_NIGHT : night;
}

static ledger_entry_t random_entry(void) {
    const shape_t *shape = &k_shapes[next_random(SHAPES)];
    int32_t night = recent_night();
    ledger_entry_t entry = lgfx_typed(shape->direction, shape->kind, shape->category,
                                      1 + (int32_t)next_random(50000), night);
    entry.till = shape->till;
    entry.recorded_utc = lgfx_time(FIRST_NIGHT + NIGHTS);
    return entry;
}

static void check_entry_outcome(uint8_t refusal) {
    const ev_t *fact = lgfx_fact(0);
    if (refusal != 0) {
        expect(lgfx_last_reason() == refusal);
        return;
    }
    expect(fact != NULL && fact->h.type == LEDGER_ENTRY_ADDED && lgfx_added(fact).entry == g_model.n_entries + 1u);
}

static void step_add(void) {
    ledger_entry_t entry = random_entry();
    uint8_t refusal;
    if (next_random(4) == 0) entry.flags = LEDGER_FLAG_BEFORE_COUNT;
    if (next_random(8) == 0 && g_model.n_entries > 0) entry.replaces = 1 + next_random(g_model.n_entries);
    refusal = lgm_entry_refusal(&g_model, &entry);
    (void)lgfx_add(&g_store, &entry);
    check_entry_outcome(refusal);
    if (refusal == 0) (void)lgm_add_entry(&g_model, &entry);
}

static void step_void(void) {
    uint32_t entry = g_model.n_entries == 0 ? 1 : 1 + next_random(g_model.n_entries);
    uint8_t flags = next_random(2) == 0 ? LEDGER_FLAG_BEFORE_COUNT : 0;
    uint8_t refusal = lgm_void_refusal(&g_model, entry, flags);
    uint32_t number = lgfx_void(&g_store, entry, flags);
    if (refusal != 0) {
        expect(number == 0 && lgfx_last_reason() == refusal);
        return;
    }
    expect(number == g_model.n_voids + 1u);
    lgm_void(&g_model, entry);
}

static int32_t counted_near(int64_t book) {
    int64_t counted = book + (int64_t)next_random(4001) - 2000;
    if (counted < 0) return 0;
    return counted > LEDGER_COUNT_MAX_CENTS ? LEDGER_COUNT_MAX_CENTS : (int32_t)counted;
}

static uint8_t predicted_count_refusal(int32_t night, int64_t difference, bool settle) {
    uint8_t refusal = lgm_count_refusal(&g_model, night);
    if (refusal != 0 || !settle) return refusal;
    return difference > LEDGER_ENTRY_MAX_CENTS || difference < -LEDGER_ENTRY_MAX_CENTS ? LEDGER_REJECT_BAD_AMOUNT : 0;
}

static void step_count(void) {
    int32_t night = next_random(4) == 0 ? recent_night() : today();
    int64_t book = lgm_balance_before(&g_model, g_model.n_lines);
    int32_t counted = counted_near(book);
    bool settle = next_random(3) != 0;
    ledger_count_t count = lgfx_count(night, counted, settle);
    uint8_t refusal = predicted_count_refusal(night, counted - book, settle);
    uint32_t count_id;
    count.counted_utc = lgfx_time(FIRST_NIGHT + NIGHTS);
    count_id = lgfx_record(&g_store, &count);
    if (refusal != 0) {
        expect(count_id == 0 && lgfx_last_reason() == refusal);
        return;
    }
    expect(count_id == g_model.n_counts + 1u);
    (void)lgm_add_count(&g_model, night, counted, settle);
}

static void prepare_imports(void) {
    uint32_t row;
    for (row = 0; row < IMPORT_ROWS; row++) {
        ledger_entry_t entry = random_entry();
        entry.night = FIRST_NIGHT + (int32_t)(row / IMPORT_KEYS);
        entry.recorded_by = 0;
        entry.recorded_utc = 0;
        entry.import_key = row % IMPORT_KEYS + 1u;
        entry.flags = next_random(5) == 0 ? LEDGER_FLAG_PROVISIONAL : 0;
        g_rows[row] = entry;
        g_row_done[row] = false;
    }
    for (row = 0; row < DELIVERIES; row++) g_deliveries[row] = (uint16_t)(row % IMPORT_ROWS);
    for (row = DELIVERIES - 1u; row > 0; row--) {
        uint32_t other = next_random(row + 1u);
        uint16_t kept = g_deliveries[row];
        g_deliveries[row] = g_deliveries[other];
        g_deliveries[other] = kept;
    }
}

static void step_import(uint32_t delivery) {
    uint16_t row = g_deliveries[delivery % DELIVERIES];
    const ledger_entry_t *entry = &g_rows[row];
    uint8_t refusal = g_row_done[row] ? LGFX_NO_FACT : lgm_entry_refusal(&g_model, entry);
    unsigned facts = lgfx_send(&g_store, LEDGER_PUT_IMPORTED_ENTRY, entry, sizeof *entry);
    if (refusal == LGFX_NO_FACT) {
        expect(facts == 0);
        return;
    }
    check_entry_outcome(refusal);
    if (refusal != 0) return;
    (void)lgm_add_entry(&g_model, entry);
    g_row_done[row] = true;
}

static void run_steps(unsigned steps) {
    unsigned step, deliveries = 0;
    for (step = 0; step < steps; step++, g_step++) {
        uint32_t choice = next_random(100);
        if (choice < 45) {
            step_add();
        } else if (choice < 57) {
            step_void();
        } else if (choice < 63) {
            step_count();
        } else {
            step_import(deliveries++);
        }
    }
}

static bool order_and_balances_match(void) {
    ledger_filter_t filter = lgfx_everything();
    size_t matched = 0, skip = 0, written, slot;
    bool same = true;
    do {
        written = ledger_lines(&g_store.ledger, &filter, skip, g_views, VIEWS, &matched);
        for (slot = 0; slot < written; slot++) {
            uint16_t line = g_model.order[skip + slot];
            uint16_t seen = g_views[slot].count != 0 ? (uint16_t)(LGM_COUNT_LINE | g_views[slot].count)
                                                   : (uint16_t)g_views[slot].entry;
            int64_t balance = lgm_balance_before(&g_model, (uint32_t)(skip + slot + 1u));
            same = same && line == seen && g_views[slot].balance_cents == balance;
        }
        skip += written;
    } while (written == VIEWS);
    return same && matched == g_model.n_lines;
}

static bool count_views_match(void) {
    uint32_t count, slot;
    bool same = true;
    for (count = 1; count <= g_model.n_counts; count++) {
        ledger_count_view_t view;
        uint16_t line = (uint16_t)(LGM_COUNT_LINE | count);
        for (slot = 0; slot < g_model.n_lines && g_model.order[slot] != line; slot++) continue;
        same = same && ledger_count_view(&g_store.ledger, count, &view) &&
               view.difference_cents == g_model.counts[count].counted_cents - lgm_balance_before(&g_model, slot) &&
               ledger_count(&g_store.ledger, count)->correction_entry == g_model.counts[count].correction;
    }
    return same;
}

static bool cells_match(int32_t from_night, int32_t to_night) {
    uint8_t direction, kind, category;
    uint32_t entries;
    bool same = ledger_totals(&g_store.ledger, from_night, to_night, &g_totals);
    for (direction = 1; direction < LEDGER_DIRECTION_SLOTS; direction++) {
        for (kind = 1; kind < LEDGER_KIND_SLOTS; kind++) {
            for (category = 1; category < LEDGER_CATEGORY_SLOTS; category++) {
                int64_t cents = lgm_cell(&g_model, from_night, to_night, direction, kind, category, &entries);
                same = same && g_totals.cents[direction][kind][category] == cents &&
                       g_totals.entries[direction][kind][category] == entries;
            }
        }
    }
    return same && g_totals.voided == lgm_voided_between(&g_model, from_night, to_night) &&
           g_totals.opening_cents == lgm_balance_after_night(&g_model, from_night - 1) &&
           g_totals.closing_cents == lgm_balance_after_night(&g_model, to_night);
}

static bool balances_match_at_several_nights(void) {
    int32_t night;
    bool same = ledger_balance(&g_store.ledger) == lgm_balance_after_night(&g_model, LEDGER_NIGHT_MAX);
    for (night = FIRST_NIGHT - 1; night <= FIRST_NIGHT + NIGHTS; night += 5) {
        same = same && ledger_balance_after(&g_store.ledger, night) == lgm_balance_after_night(&g_model, night);
        same = same && cells_match(FIRST_NIGHT - 1, night) && cells_match(night, night + 3);
    }
    return same;
}

static void start(uint64_t seed) {
    lgfx_reset(&g_store);
    lgm_reset(&g_model);
    g_random = seed;
    g_mismatches = 0;
    g_step = 0;
    prepare_imports();
}

static void t_a_long_mixed_sequence_matches_the_live_entries(ctest_t *t) {
    start(0x9E3779B97F4A7C15u);
    run_steps(STEPS / 2);
    CHECK(t, order_and_balances_match());
    CHECK(t, balances_match_at_several_nights());
    run_steps(STEPS / 2);
    CHECK_EQ_U64(t, g_mismatches, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, g_model.n_entries);
    CHECK_EQ_U64(t, g_store.ledger.n_counts, g_model.n_counts);
    CHECK_EQ_U64(t, g_store.ledger.n_voids, g_model.n_voids);
    CHECK(t, order_and_balances_match());
    CHECK(t, count_views_match());
    CHECK(t, balances_match_at_several_nights());
    CHECK(t, g_model.n_counts > 60);
    CHECK(t, g_model.n_voids > 80);
    CHECK(t, g_model.n_entries > 500);
}

static void t_another_seed_matches_too_and_replays_to_the_same_bytes(ctest_t *t) {
    static lgfx_store_t replayed;
    lgfx_log_reset();
    start(0x243F6A8885A308D3u);
    run_steps(STEPS);
    CHECK_EQ_U64(t, g_mismatches, 0);
    CHECK(t, order_and_balances_match());
    CHECK(t, count_views_match());
    CHECK(t, balances_match_at_several_nights());
    CHECK(t, lgfx_log_size() < LGFX_LOG_CAP);
    lgfx_replay(&replayed);
    CHECK_EQ_MEM(t, &replayed.ledger, sizeof replayed.ledger, &g_store.ledger, sizeof g_store.ledger);
    CHECK_EQ_MEM(t, &replayed.texts, sizeof replayed.texts, &g_store.texts, sizeof g_store.texts);
}

CTEST_SUITE("ledger_property",
    {"a_long_mixed_sequence_matches_the_live_entries", t_a_long_mixed_sequence_matches_the_live_entries},
    {"another_seed_matches_too_and_replays_to_the_same_bytes",
     t_another_seed_matches_too_and_replays_to_the_same_bytes})
