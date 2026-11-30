#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum { KIND = NOTIFY_KIND_INVOICE_UNPAID, LAST_SLOT = NOTIFY_INDEX_SLOTS - 1, SEARCH_LIMIT = 4000000 };

static nfx_store_t g_store;

static uint32_t slot_of(uint16_t kind, uint32_t number) {
    uint8_t subject[CLUB_ID_BYTES];
    uint32_t hash = 2166136261u;
    size_t position;
    nfx_subject(subject, number);
    hash = (hash ^ (uint8_t)(kind & 0xFF)) * 16777619u;
    hash = (hash ^ (uint8_t)(kind >> 8)) * 16777619u;
    for (position = 0; position < CLUB_ID_BYTES; position++) hash = (hash ^ subject[position]) * 16777619u;
    return hash & LAST_SLOT;
}

static uint32_t next_in_slot(uint32_t slot, uint32_t after) {
    uint32_t number;
    for (number = after + 1u; number < SEARCH_LIMIT; number++) {
        if (slot_of(KIND, number) == slot) return number;
    }
    return 0;
}

static bool raised(uint32_t number) {
    uint8_t subject[CLUB_ID_BYTES];
    nfx_subject(subject, number);
    return notify_raised(&g_store.records, KIND, subject);
}

static void t_the_slot_follows_fnv_1a_over_kind_and_subject(ctest_t *t) {
    uint32_t slot = slot_of(KIND, NFX_SUBJECT);
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, NFX_SUBJECT), 1);
    CHECK_EQ_U64(t, g_store.records.index[slot], 1);
    CHECK(t, raised(NFX_SUBJECT));
}

static void t_colliding_pairs_probe_to_the_next_slot(ctest_t *t) {
    uint32_t first = 1;
    uint32_t slot = slot_of(KIND, first);
    uint32_t second = next_in_slot(slot, first);
    uint32_t third = next_in_slot(slot, second);
    CHECK(t, second != 0 && third != 0 && slot != LAST_SLOT);
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, first), 1);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, second), 2);
    CHECK_EQ_U64(t, g_store.records.index[slot], 1);
    CHECK_EQ_U64(t, g_store.records.index[slot + 1u], 2);
    CHECK(t, raised(first));
    CHECK(t, raised(second));
    CHECK(t, !raised(third));
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, second), 0);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, third), 3);
}

static void t_probing_wraps_from_the_last_slot_to_the_first(ctest_t *t) {
    uint32_t first = next_in_slot(LAST_SLOT, 0);
    uint32_t second = next_in_slot(LAST_SLOT, first);
    uint32_t third = next_in_slot(LAST_SLOT, second);
    CHECK(t, first != 0 && second != 0 && third != 0);
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, first), 1);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, second), 2);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, third), 3);
    CHECK_EQ_U64(t, g_store.records.index[LAST_SLOT], 1);
    CHECK_EQ_U64(t, g_store.records.index[0], 2);
    CHECK_EQ_U64(t, g_store.records.index[1], 3);
    CHECK(t, raised(second));
    CHECK(t, raised(third));
}

static void t_a_pair_differing_only_in_kind_is_not_found(ctest_t *t) {
    uint8_t subject[CLUB_ID_BYTES];
    nfx_reset(&g_store);
    nfx_subject(subject, NFX_SUBJECT);
    CHECK_EQ_U64(t, nfx_open(&g_store, KIND, NFX_SUBJECT), 1);
    CHECK(t, !notify_raised(&g_store.records, NOTIFY_KIND_PAYMENT_OVERDUE, subject));
    subject[15] = 1;
    CHECK(t, !notify_raised(&g_store.records, KIND, subject));
    CHECK(t, !notify_raised(NULL, KIND, subject));
    CHECK(t, !notify_raised(&g_store.records, KIND, NULL));
}

CTEST_SUITE("alerts_index",
    {"the_slot_follows_fnv_1a_over_kind_and_subject", t_the_slot_follows_fnv_1a_over_kind_and_subject},
    {"colliding_pairs_probe_to_the_next_slot", t_colliding_pairs_probe_to_the_next_slot},
    {"probing_wraps_from_the_last_slot_to_the_first", t_probing_wraps_from_the_last_slot_to_the_first},
    {"a_pair_differing_only_in_kind_is_not_found", t_a_pair_differing_only_in_kind_is_not_found})
