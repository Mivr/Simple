#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

ev_t sfx_ev(uint16_t type, const void *payload, size_t bytes);
unsigned sfx_react(const sales_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap);
bool sfx_income_balances(const sales_night_t *night);
uint32_t smodel_random_below(uint64_t *state, uint32_t bound);
sales_receipt_t smodel_invent(uint64_t *state, uint32_t id, int32_t night);
void smodel_normalise(sales_receipt_t *receipt);
void smodel_expect(sales_night_t *night, const sales_receipt_t *receipt);
bool smodel_kept_is(const sales_kept_t *kept, const sales_receipt_t *receipt);

enum {
    RECEIPTS = 700,
    VERSIONS_MAX = 4,
    COPIES_MAX = 3,
    DELIVERIES_CAP = RECEIPTS * VERSIONS_MAX * COPIES_MAX,
    FIRST_NIGHT = 20790,
    NIGHTS = 9
};

static sales_receipt_t g_deliveries[DELIVERIES_CAP];
static sales_receipt_t g_final[RECEIPTS + 1];
static ev_t g_facts[DELIVERIES_CAP * 2];
static sales_night_t g_expected[NIGHTS];
static bool g_touched[NIGHTS];
static sales_slice_t g_s, g_replayed;
static uint64_t g_state;
static size_t g_n_deliveries, g_n_facts;

static uint32_t random_below(uint32_t bound) {
    return smodel_random_below(&g_state, bound);
}

static sales_receipt_t invent_version(uint32_t id) {
    return smodel_invent(&g_state, id, FIRST_NIGHT + (int32_t)random_below(NIGHTS));
}

static void add_copies(const sales_receipt_t *version) {
    uint32_t copies = 1u + random_below(COPIES_MAX), copy;
    for (copy = 0; copy < copies; copy++) {
        sales_receipt_t delivered = *version;
        if (delivered.status == SALES_STATUS_COMPLETE && copy > 0) delivered.complete_utc -= copy;
        g_deliveries[g_n_deliveries++] = delivered;
    }
}

static void invent_deliveries(void) {
    uint32_t id, version;
    g_n_deliveries = 0;
    for (id = 1; id <= RECEIPTS; id++) {
        uint32_t versions = 1u + random_below(VERSIONS_MAX);
        for (version = 0; version < versions; version++) {
            sales_receipt_t invented = invent_version(id);
            add_copies(&invented);
        }
    }
}

static void shuffle_deliveries(void) {
    size_t at;
    for (at = g_n_deliveries - 1u; at > 0; at--) {
        size_t other = random_below((uint32_t)(at + 1u));
        sales_receipt_t held = g_deliveries[at];
        g_deliveries[at] = g_deliveries[other];
        g_deliveries[other] = held;
    }
}

static void deliver_one(const sales_receipt_t *receipt) {
    ev_t command = sfx_ev(SALES_PUT_RECEIPT, receipt, sizeof *receipt);
    unsigned emitted = sfx_react(&g_s, &command, &g_facts[g_n_facts], 2), at;
    for (at = 0; at < emitted && at < 2; at++) sales_fold(&g_s, &g_facts[g_n_facts + at]);
    g_n_facts += emitted < 2 ? emitted : 2;
}

static bool differs_only_in_time(const sales_receipt_t *before, const sales_receipt_t *delivered) {
    sales_receipt_t same = *delivered;
    same.complete_utc = before->complete_utc;
    return before->receipt != 0 && memcmp(&same, before, sizeof same) == 0;
}

static void deliver_all(void) {
    size_t at;
    memset(&g_s, 0, sizeof g_s);
    memset(g_touched, 0, sizeof g_touched);
    memset(g_final, 0, sizeof g_final);
    g_n_facts = 0;
    for (at = 0; at < g_n_deliveries; at++) {
        sales_receipt_t last = g_deliveries[at];
        deliver_one(&last);
        smodel_normalise(&last);
        if (differs_only_in_time(&g_final[last.receipt], &last)) {
            last.complete_utc = g_final[last.receipt].complete_utc;
        }
        g_final[last.receipt] = last;
        g_touched[last.night - FIRST_NIGHT] = true;
    }
}

static void expect_from_final_states(void) {
    uint32_t id;
    int32_t at;
    memset(g_expected, 0, sizeof g_expected);
    for (at = 0; at < NIGHTS; at++) {
        g_expected[at].night = FIRST_NIGHT + at;
        g_expected[at].source = SALES_SOURCE_RECEIPTS;
    }
    for (id = 1; id <= RECEIPTS; id++) smodel_expect(&g_expected[g_final[id].night - FIRST_NIGHT], &g_final[id]);
}

static void run_seed(uint64_t seed) {
    g_state = seed;
    invent_deliveries();
    shuffle_deliveries();
    deliver_all();
    expect_from_final_states();
}

static unsigned nights_matching_their_final_receipts(void) {
    unsigned matching = 0;
    int32_t at;
    for (at = 0; at < NIGHTS; at++) {
        const sales_night_t *record = sales_night(&g_s, FIRST_NIGHT + at);
        if (!g_touched[at] && record == NULL) matching++;
        if (record != NULL && memcmp(record, &g_expected[at], sizeof *record) == 0 && sfx_income_balances(record)) {
            matching++;
        }
    }
    return matching;
}

static unsigned receipts_kept_in_their_final_state(void) {
    unsigned matching = 0;
    uint32_t id;
    for (id = 1; id <= RECEIPTS; id++) matching += smodel_kept_is(sales_receipt(&g_s, id), &g_final[id]) ? 1u : 0u;
    return matching;
}

static void check_seed(ctest_t *t, uint64_t seed) {
    run_seed(seed);
    CHECK(t, g_n_deliveries > RECEIPTS * 2u);
    CHECK_EQ_U64(t, nights_matching_their_final_receipts(), NIGHTS);
    CHECK_EQ_U64(t, receipts_kept_in_their_final_state(), RECEIPTS);
    CHECK_EQ_U64(t, g_s.n_kept, RECEIPTS);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
}

static void t_shuffled_deliveries_leave_nights_equal_to_final_receipts(ctest_t *t) {
    check_seed(t, 1);
    check_seed(t, 20261129);
    check_seed(t, 0xC0FFEE);
}

static size_t deliver_final_states_again(void) {
    size_t before = g_n_facts;
    uint32_t id;
    for (id = 1; id <= RECEIPTS; id++) deliver_one(&g_final[id]);
    return g_n_facts - before;
}

static void t_delivering_the_final_states_again_emits_nothing(ctest_t *t) {
    run_seed(7);
    CHECK_EQ_U64(t, deliver_final_states_again(), 0);
    CHECK_EQ_U64(t, nights_matching_their_final_receipts(), NIGHTS);
}

static void t_replaying_the_facts_rebuilds_the_same_bytes(ctest_t *t) {
    size_t at;
    run_seed(11);
    memset(&g_replayed, 0, sizeof g_replayed);
    for (at = 0; at < g_n_facts; at++) sales_fold(&g_replayed, &g_facts[at]);
    CHECK(t, g_n_facts > RECEIPTS);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_s, sizeof g_s);
}

static void t_open_receipts_are_the_final_open_ones(ctest_t *t) {
    static uint32_t listed[RECEIPTS];
    uint32_t id, expected = 0;
    size_t count, at = 0;
    bool ascending_and_open = true;
    run_seed(13);
    count = sales_open_receipts(&g_s, listed, RECEIPTS);
    for (id = 1; id <= RECEIPTS; id++) {
        if (g_final[id].status != SALES_STATUS_OPEN) continue;
        expected++;
        if (at >= count || listed[at++] != id) ascending_and_open = false;
    }
    CHECK_EQ_U64(t, count, expected);
    CHECK(t, ascending_and_open);
}

static int64_t hours_cents(const sales_night_t *night, unsigned row) {
    int64_t sum = 0;
    unsigned hour;
    for (hour = 0; hour < SALES_NIGHT_HOURS; hour++) sum += night->hours[row][hour].cents;
    return sum;
}

static int64_t split_income(const sales_night_t *night, unsigned row) {
    int64_t sum = 0;
    unsigned part;
    for (part = 0; part < SALES_SPLIT_PARTS; part++) {
        const sales_split_t *split = &night->split[row][part];
        sum += split->cash_cents + split->card_cents + split->other_cents - split->tip_cents;
    }
    return sum;
}

static bool hours_and_split_add_up(const sales_night_t *record) {
    return hours_cents(record, SALES_SPLIT_DOOR) == record->door_cents &&
           hours_cents(record, SALES_SPLIT_BAR) == record->bar_cents &&
           split_income(record, SALES_SPLIT_DOOR) == record->door_cents &&
           split_income(record, SALES_SPLIT_BAR) == record->bar_cents;
}

static unsigned nights_whose_hours_and_split_add_up(void) {
    unsigned matching = 0;
    int32_t at;
    for (at = 0; at < NIGHTS; at++) {
        const sales_night_t *record = sales_night(&g_s, FIRST_NIGHT + at);
        if (record != NULL && hours_and_split_add_up(record)) matching++;
    }
    return matching;
}

static void t_hours_and_split_add_up_to_the_register_totals(ctest_t *t) {
    run_seed(17);
    CHECK_EQ_U64(t, nights_matching_their_final_receipts(), NIGHTS);
    CHECK_EQ_U64(t, nights_whose_hours_and_split_add_up(), NIGHTS);
}

CTEST_SUITE("sales_property",
    {"hours_and_split_add_up_to_the_register_totals", t_hours_and_split_add_up_to_the_register_totals},
    {"shuffled_deliveries_leave_nights_equal_to_final_receipts",
     t_shuffled_deliveries_leave_nights_equal_to_final_receipts},
    {"delivering_the_final_states_again_emits_nothing", t_delivering_the_final_states_again_emits_nothing},
    {"replaying_the_facts_rebuilds_the_same_bytes", t_replaying_the_facts_rebuilds_the_same_bytes},
    {"open_receipts_are_the_final_open_ones", t_open_receipts_are_the_final_open_ones})
