#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"
#include "systems/money/money/sales/tests/sales_model.h"

enum {
    RECEIPTS = 700,
    VERSIONS_MAX = 4,
    COPIES_MAX = 3,
    DELIVERIES_CAP = RECEIPTS * VERSIONS_MAX * COPIES_MAX,
    FACTS_CAP = DELIVERIES_CAP * 2,
    FACT_BYTES = 40,
    FIRST_NIGHT = 20790,
    NIGHTS = 9
};

typedef struct fact_copy {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[FACT_BYTES];
} fact_copy;

static money_sales_receipt deliveries[DELIVERIES_CAP];
static money_sales_receipt finals[RECEIPTS + 1];
static fact_copy facts[FACTS_CAP];
static money_sales_shared_night expected[NIGHTS];
static bool touched[NIGHTS];
static money_sales_shared_sales part;
static money_sales_shared_sales replayed;
static direct_sink sink;
static uint64_t random_state;
static size_t delivery_count;
static size_t fact_count;
static bool outputs_valid;

static uint32_t random_below(uint32_t bound) {
    return smodel_random_below(&random_state, bound);
}

static void add_copies(const money_sales_receipt *version) {
    uint32_t copies = 1u + random_below(COPIES_MAX);
    for (uint32_t copy = 0; copy < copies; copy++) {
        money_sales_receipt delivered = *version;
        if (delivered.status == MONEY_RECEIPT_COMPLETE && copy > 0) delivered.complete_utc -= copy;
        deliveries[delivery_count++] = delivered;
    }
}

static void invent_deliveries(void) {
    delivery_count = 0;
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) {
        uint32_t versions = 1u + random_below(VERSIONS_MAX);
        for (uint32_t version = 0; version < versions; version++) {
            money_sales_receipt invented = smodel_invent(&random_state, receipt, FIRST_NIGHT + (int32_t)random_below(NIGHTS));
            add_copies(&invented);
        }
    }
}

static void shuffle_deliveries(void) {
    for (size_t place = delivery_count - 1u; place > 0; place--) {
        size_t other = random_below((uint32_t)(place + 1u));
        money_sales_receipt held = deliveries[place];
        deliveries[place] = deliveries[other];
        deliveries[other] = held;
    }
}

static void keep_facts(void) {
    for (uint32_t index = 0; index < sink.commits && fact_count < FACTS_CAP; index++) {
        if (sink.kinds[index] == MONEY_SALES_NIGHT_FIGURES || sink.lengths[index] > FACT_BYTES) continue;
        facts[fact_count].kind = sink.kinds[index];
        facts[fact_count].length = sink.lengths[index];
        memcpy(facts[fact_count].bytes, sink.bytes[index], sink.lengths[index]);
        fact_count++;
    }
}

static void deliver_one(const money_sales_receipt *receipt) {
    direct_put(&part, receipt, &sink);
    outputs_valid = outputs_valid && direct_outputs_valid(&sink);
    direct_fold_outputs(&part, &sink);
    keep_facts();
}

static bool differs_only_in_time(const money_sales_receipt *before, const money_sales_receipt *delivered) {
    money_sales_receipt same = *delivered;
    same.complete_utc = before->complete_utc;
    return before->receipt != 0 && memcmp(&same, before, sizeof same) == 0;
}

static void deliver_all(void) {
    memset(&part, 0, sizeof part);
    memset(touched, 0, sizeof touched);
    memset(finals, 0, sizeof finals);
    fact_count = 0;
    outputs_valid = true;
    for (size_t index = 0; index < delivery_count; index++) {
        money_sales_receipt last = deliveries[index];
        deliver_one(&last);
        smodel_normalise(&last);
        if (differs_only_in_time(&finals[last.receipt], &last)) last.complete_utc = finals[last.receipt].complete_utc;
        finals[last.receipt] = last;
        touched[last.night - FIRST_NIGHT] = true;
    }
}

static void expect_from_final_states(void) {
    memset(expected, 0, sizeof expected);
    for (int32_t index = 0; index < NIGHTS; index++) {
        expected[index].night = FIRST_NIGHT + index;
        expected[index].source = MONEY_SOURCE_RECEIPTS;
    }
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) smodel_expect(&expected[finals[receipt].night - FIRST_NIGHT], &finals[receipt]);
}

static void run_seed(uint64_t seed) {
    random_state = seed;
    invent_deliveries();
    shuffle_deliveries();
    deliver_all();
    expect_from_final_states();
}

static unsigned nights_matching_their_final_receipts(void) {
    unsigned matching = 0;
    for (int32_t index = 0; index < NIGHTS; index++) {
        const money_sales_shared_night *record = money_sales_shared_night_of(&part, FIRST_NIGHT + index);
        if (!touched[index] && record == NULL) matching++;
        if (record != NULL && memcmp(record, &expected[index], sizeof *record) == 0 && bench_income_balances(record)) {
            matching++;
        }
    }
    return matching;
}

static unsigned receipts_kept_in_their_final_state(void) {
    unsigned matching = 0;
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) {
        matching += smodel_kept_is(money_sales_shared_receipt(&part, receipt), &finals[receipt]) ? 1u : 0u;
    }
    return matching;
}

static void check_seed(ctest_t *test, uint64_t seed) {
    run_seed(seed);
    CHECK(test, delivery_count > RECEIPTS * 2u);
    CHECK(test, outputs_valid);
    CHECK_EQ_U64(test, nights_matching_their_final_receipts(), NIGHTS);
    CHECK_EQ_U64(test, receipts_kept_in_their_final_state(), RECEIPTS);
    CHECK_EQ_U64(test, part.n_kept, RECEIPTS);
    CHECK_EQ_U64(test, part.n_rejected, 0);
}

static void t_shuffled_deliveries_leave_nights_equal_to_final_receipts(ctest_t *test) {
    check_seed(test, 1);
    check_seed(test, 20261129);
    check_seed(test, 0xC0FFEE);
}

static size_t deliver_final_states_again(void) {
    size_t emitted = 0;
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) {
        deliver_one(&finals[receipt]);
        emitted += sink.commits;
    }
    return emitted;
}

static void t_delivering_the_final_states_again_emits_nothing(ctest_t *test) {
    run_seed(7);
    CHECK_EQ_U64(test, deliver_final_states_again(), 0);
    CHECK_EQ_U64(test, nights_matching_their_final_receipts(), NIGHTS);
}

static void t_replaying_the_facts_rebuilds_the_same_bytes(ctest_t *test) {
    run_seed(11);
    memset(&replayed, 0, sizeof replayed);
    for (size_t index = 0; index < fact_count; index++) {
        direct_fold(&replayed, facts[index].kind, facts[index].bytes, facts[index].length);
    }
    CHECK(test, fact_count > RECEIPTS);
    CHECK(test, fact_count < FACTS_CAP);
    CHECK_EQ_MEM(test, &replayed, sizeof replayed, &part, sizeof part);
}

static void t_open_receipts_are_the_final_open_ones(ctest_t *test) {
    static uint32_t listed[RECEIPTS];
    uint32_t expected_open = 0;
    size_t count;
    size_t place = 0;
    bool ascending_and_open = true;
    run_seed(13);
    count = money_sales_shared_open_receipts(&part, listed, RECEIPTS);
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) {
        if (finals[receipt].status != MONEY_RECEIPT_OPEN) continue;
        expected_open++;
        if (place >= count || listed[place++] != receipt) ascending_and_open = false;
    }
    CHECK_EQ_U64(test, count, expected_open);
    CHECK(test, ascending_and_open);
}

static int64_t hours_cents(const money_sales_shared_night *night, unsigned row) {
    int64_t sum = 0;
    for (unsigned hour = 0; hour < MONEY_SALES_SHARED_HOURS; hour++) sum += night->hours[row][hour].cents;
    return sum;
}

static int64_t split_income(const money_sales_shared_night *night, unsigned row) {
    int64_t sum = 0;
    for (unsigned half = 0; half < MONEY_SALES_SHARED_PARTS; half++) {
        const money_sales_shared_split *split = &night->split[row][half];
        sum += split->cash_cents + split->card_cents + split->other_cents - split->tip_cents;
    }
    return sum;
}

static bool hours_and_split_add_up(const money_sales_shared_night *record) {
    return hours_cents(record, MONEY_SALES_SHARED_LANE_DOOR) == record->door_cents &&
           hours_cents(record, MONEY_SALES_SHARED_LANE_BAR) == record->bar_cents &&
           split_income(record, MONEY_SALES_SHARED_LANE_DOOR) == record->door_cents &&
           split_income(record, MONEY_SALES_SHARED_LANE_BAR) == record->bar_cents;
}

static unsigned nights_whose_hours_and_split_add_up(void) {
    unsigned matching = 0;
    for (int32_t index = 0; index < NIGHTS; index++) {
        const money_sales_shared_night *record = money_sales_shared_night_of(&part, FIRST_NIGHT + index);
        if (record != NULL && hours_and_split_add_up(record)) matching++;
    }
    return matching;
}

static void t_hours_and_split_add_up_to_the_register_totals(ctest_t *test) {
    run_seed(17);
    CHECK_EQ_U64(test, nights_matching_their_final_receipts(), NIGHTS);
    CHECK_EQ_U64(test, nights_whose_hours_and_split_add_up(), NIGHTS);
}

CTEST_SUITE("sales_property",
            {"hours_and_split_add_up_to_the_register_totals", t_hours_and_split_add_up_to_the_register_totals},
            {"shuffled_deliveries_leave_nights_equal_to_final_receipts",
             t_shuffled_deliveries_leave_nights_equal_to_final_receipts},
            {"delivering_the_final_states_again_emits_nothing", t_delivering_the_final_states_again_emits_nothing},
            {"replaying_the_facts_rebuilds_the_same_bytes", t_replaying_the_facts_rebuilds_the_same_bytes},
            {"open_receipts_are_the_final_open_ones", t_open_receipts_are_the_final_open_ones})
