#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { KIND = NOTIFY_KIND_INVOICE_UNPAID, LAST_SLOT = ALERTS_INDEX_SLOTS - 1, SEARCH_LIMIT = 4000000 };

static uint32_t slot_of(uint16_t kind, uint32_t number) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    uint32_t hash = 2166136261u;
    alerts_bench_subject(subject, number);
    hash = (hash ^ (uint8_t)(kind & 0xFFu)) * 16777619u;
    hash = (hash ^ (uint8_t)(kind >> 8)) * 16777619u;
    for (uint32_t place = 0; place < NOTIFY_SUBJECT_BYTES; place++) hash = (hash ^ subject[place]) * 16777619u;
    return hash & LAST_SLOT;
}

static uint32_t next_in_slot(uint32_t slot, uint32_t after) {
    for (uint32_t number = after + 1u; number < SEARCH_LIMIT; number++) {
        if (slot_of(KIND, number) == slot) return number;
    }
    return 0;
}

static bool raised(uint32_t number) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    alerts_bench_subject(subject, number);
    return alerts_raised(alerts_bench_list(), KIND, subject);
}

static void t_the_slot_follows_fnv_1a_over_kind_and_subject(ctest_t *test) {
    uint32_t slot = slot_of(KIND, 31);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(KIND, 31), 1);
    CHECK_EQ_U64(test, alerts_bench_list()->index[slot], 1);
    CHECK(test, raised(31));
}

static void t_colliding_pairs_probe_to_the_next_slot(ctest_t *test) {
    uint32_t slot = slot_of(KIND, 1);
    uint32_t second = next_in_slot(slot, 1);
    uint32_t third = next_in_slot(slot, second);
    CHECK(test, second != 0 && third != 0 && slot != LAST_SLOT);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(KIND, 1), 1);
    CHECK_EQ_U64(test, alerts_bench_record(KIND, second), 2);
    CHECK_EQ_U64(test, alerts_bench_list()->index[slot], 1);
    CHECK_EQ_U64(test, alerts_bench_list()->index[slot + 1u], 2);
    CHECK(test, raised(1) && raised(second) && !raised(third));
    CHECK_EQ_U64(test, alerts_bench_record(KIND, second), 0);
    CHECK_EQ_U64(test, alerts_bench_record(KIND, third), 3);
}

static void t_probing_wraps_from_the_last_slot_to_the_first(ctest_t *test) {
    uint32_t first = next_in_slot(LAST_SLOT, 0);
    uint32_t second = next_in_slot(LAST_SLOT, first);
    uint32_t third = next_in_slot(LAST_SLOT, second);
    CHECK(test, first != 0 && second != 0 && third != 0);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(KIND, first), 1);
    CHECK_EQ_U64(test, alerts_bench_record(KIND, second), 2);
    CHECK_EQ_U64(test, alerts_bench_record(KIND, third), 3);
    CHECK_EQ_U64(test, alerts_bench_list()->index[LAST_SLOT], 1);
    CHECK_EQ_U64(test, alerts_bench_list()->index[0], 2);
    CHECK_EQ_U64(test, alerts_bench_list()->index[1], 3);
    CHECK(test, raised(second) && raised(third));
}

static void t_a_pair_differing_only_in_kind_is_not_found(ctest_t *test) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    CHECK(test, alerts_bench_open());
    alerts_bench_subject(subject, 31);
    CHECK_EQ_U64(test, alerts_bench_record(KIND, 31), 1);
    CHECK(test, !alerts_raised(alerts_bench_list(), NOTIFY_KIND_PAYMENT_OVERDUE, subject));
    subject[15] = 1;
    CHECK(test, !alerts_raised(alerts_bench_list(), KIND, subject));
    CHECK(test, !alerts_raised(NULL, KIND, subject));
    CHECK(test, !alerts_raised(alerts_bench_list(), KIND, NULL));
}

CTEST_SUITE("alerts_index",
            {"the_slot_follows_fnv_1a_over_kind_and_subject", t_the_slot_follows_fnv_1a_over_kind_and_subject},
            {"colliding_pairs_probe_to_the_next_slot", t_colliding_pairs_probe_to_the_next_slot},
            {"probing_wraps_from_the_last_slot_to_the_first", t_probing_wraps_from_the_last_slot_to_the_first},
            {"a_pair_differing_only_in_kind_is_not_found", t_a_pair_differing_only_in_kind_is_not_found})
