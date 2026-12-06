#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/flip.h"

enum { STEP_FIRST = 2104, PAYLOAD_BYTES = 37, PATTERN_SEED = 0x5Bu, NEAR_OWNED_BYTE = FLIP_OWNED_AT + 2 };

typedef enum guard_kind { GUARD_HANDLER, GUARD_NEAR_FOLD, GUARD_LATE_FOLD } guard_kind;

static evstep_work guard_work;
static unsigned char call_payload[PAYLOAD_BYTES];

static lab_kit *open_guards(uint32_t first, const unsigned char *payload, uint32_t payload_bytes) {
    lab_kit *kit = flip_open();
    for (uint32_t index = 0; index < first; index++) kit->area.bytes[index] = (unsigned char)(PATTERN_SEED + index * 7u);
    evstep_begin(&guard_work, &kit->engine, &kit->area, 0);
    evstep_guard_open(&guard_work, 0, payload, payload_bytes);
    guard_work.turn.first = first;
    guard_work.end = first;
    return kit;
}

static ev_refusal guard_once(guard_kind kind) {
    if (kind == GUARD_HANDLER) {
        evstep_guard_before(&guard_work);
        return evstep_guard_after(&guard_work);
    }
    if (kind == GUARD_NEAR_FOLD) {
        evstep_guard_fold_before(&guard_work, flip_states[FLIP_NEAR_STATE].bytes + FLIP_OWNED_AT, FLIP_OWNED_BYTES);
    } else {
        evstep_guard_fold_before(&guard_work, flip_states[FLIP_LATE_STATE].bytes, FLIP_KEEP_BYTES);
    }
    return evstep_guard_fold_after(&guard_work);
}

static ev_refusal write_between(guard_kind first, uint16_t state, uint32_t offset, guard_kind second) {
    ev_refusal reason;
    (void)open_guards(0, NULL, 0);
    reason = guard_once(first);
    if (reason != EV_REFUSED_NONE) return reason;
    flip_states[state].bytes[offset] ^= 0x10u;
    return guard_once(second);
}

static ev_refusal nothing_between(guard_kind first, guard_kind second) {
    ev_refusal reason;
    (void)open_guards(0, NULL, 0);
    reason = guard_once(first);
    if (reason != EV_REFUSED_NONE) return reason;
    return guard_once(second);
}

static void t_a_reused_digest_still_finds_a_write_between_guards(ctest_t *test) {
    CHECK_EQ_I64(test, write_between(GUARD_HANDLER, FLIP_FAR_STATE, 4, GUARD_HANDLER), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, write_between(GUARD_NEAR_FOLD, FLIP_NEAR_STATE, NEAR_OWNED_BYTE, GUARD_HANDLER),
                 EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, write_between(GUARD_HANDLER, FLIP_NEAR_STATE, NEAR_OWNED_BYTE, GUARD_NEAR_FOLD),
                 EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, write_between(GUARD_NEAR_FOLD, FLIP_NEAR_STATE, NEAR_OWNED_BYTE, GUARD_NEAR_FOLD),
                 EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, write_between(GUARD_NEAR_FOLD, FLIP_LATE_STATE, 20, GUARD_NEAR_FOLD), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, write_between(GUARD_LATE_FOLD, FLIP_LATE_STATE, 0, GUARD_HANDLER), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, write_between(GUARD_NEAR_FOLD, FLIP_FAR_STATE, 12, GUARD_LATE_FOLD), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, nothing_between(GUARD_HANDLER, GUARD_HANDLER), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, nothing_between(GUARD_NEAR_FOLD, GUARD_HANDLER), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, nothing_between(GUARD_HANDLER, GUARD_NEAR_FOLD), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, nothing_between(GUARD_NEAR_FOLD, GUARD_LATE_FOLD), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, nothing_between(GUARD_LATE_FOLD, GUARD_NEAR_FOLD), EV_REFUSED_NONE);
}

static ev_refusal plan_write_between(lab_kit *kit, bool write) {
    ev_refusal reason = guard_once(GUARD_NEAR_FOLD);
    if (reason != EV_REFUSED_NONE) return reason;
    if (write) kit->kinds[0].reserved++;
    return guard_once(GUARD_LATE_FOLD);
}

static void t_a_reused_plan_digest_still_finds_a_write_between_folds(ctest_t *test) {
    lab_kit *kit = open_guards(0, NULL, 0);
    CHECK_EQ_I64(test, plan_write_between(kit, true), EV_REFUSED_STATE_CHANGED);
    kit_restore_plan(kit);
    kit = open_guards(0, NULL, 0);
    CHECK_EQ_I64(test, plan_write_between(kit, false), EV_REFUSED_NONE);
}

static uint32_t step_bits_missed(unsigned char *bytes, uint32_t count) {
    uint32_t missed = 0;
    for (uint32_t bit = 0; bit < count * 8u; bit++) {
        evstep_guard_before(&guard_work);
        bytes[bit / 8u] ^= (unsigned char)(1u << (bit % 8u));
        if (evstep_guard_after(&guard_work) != EV_REFUSED_SEAL_BROKEN) missed++;
        bytes[bit / 8u] ^= (unsigned char)(1u << (bit % 8u));
        if (evstep_guard_after(&guard_work) != EV_REFUSED_NONE) missed++;
    }
    return missed;
}

static void t_a_change_of_any_bit_of_the_step_bytes_is_found(ctest_t *test) {
    lab_kit *kit = open_guards(STEP_FIRST, NULL, 0);
    CHECK_EQ_U64(test, step_bits_missed(kit->area.bytes, STEP_FIRST), 0);
    for (uint32_t index = 0; index < PAYLOAD_BYTES; index++) call_payload[index] = (unsigned char)(index * 29u + 3u);
    kit = open_guards(STEP_FIRST, call_payload, PAYLOAD_BYTES);
    CHECK_EQ_U64(test, step_bits_missed(kit->area.bytes, STEP_FIRST), 0);
    CHECK_EQ_U64(test, step_bits_missed(call_payload, PAYLOAD_BYTES), 0);
}

static bool table_pointer(uint32_t offset) {
    uint32_t tables = (uint32_t)offsetof(evplan, tables);
    static const uint32_t pointers[] = {offsetof(evplan_tables, kinds), offsetof(evplan_tables, refs),
                                        offsetof(evplan_tables, instances)};
    for (uint32_t index = 0; index < sizeof pointers / sizeof pointers[0]; index++) {
        if (offset >= tables + pointers[index] && offset < tables + pointers[index] + sizeof(void *)) return true;
    }
    return false;
}

static uint32_t plan_bits_missed(void *region, uint64_t count, bool object) {
    unsigned char *bytes = region;
    uint32_t missed = 0;
    for (uint64_t bit = 0; bit < count * 8u; bit++) {
        if (object && table_pointer((uint32_t)(bit / 8u))) continue;
        evstep_guard_fold_before(&guard_work, flip_states[FLIP_NEAR_STATE].bytes + FLIP_OWNED_AT, FLIP_OWNED_BYTES);
        bytes[bit / 8u] ^= (unsigned char)(1u << (bit % 8u));
        if (evstep_guard_fold_after(&guard_work) != EV_REFUSED_STATE_CHANGED) missed++;
        bytes[bit / 8u] ^= (unsigned char)(1u << (bit % 8u));
        if (evstep_guard_fold_after(&guard_work) != EV_REFUSED_NONE) missed++;
    }
    return missed;
}

static void t_a_change_of_any_bit_of_the_plan_is_found(ctest_t *test) {
    lab_kit *kit = open_guards(0, NULL, 0);
    const evplan_counts *used = &guard_work.guard.used;
    CHECK(test, used->kinds > 0 && used->refs > 0 && used->instances > 0);
    CHECK_EQ_U64(test, plan_bits_missed(&kit->plan, sizeof kit->plan, true), 0);
    CHECK_EQ_U64(test, plan_bits_missed(kit->kinds, used->kinds * sizeof kit->kinds[0], false), 0);
    CHECK_EQ_U64(test, plan_bits_missed(kit->refs, used->refs * sizeof kit->refs[0], false), 0);
    CHECK_EQ_U64(test, plan_bits_missed(kit->instances, used->instances * sizeof kit->instances[0], false), 0);
    CHECK(test, kit_plan_holds(kit));
}

CTEST_SUITE("evstep_reuse",
            {"a_reused_digest_still_finds_a_write_between_guards", t_a_reused_digest_still_finds_a_write_between_guards},
            {"a_reused_plan_digest_still_finds_a_write_between_folds",
             t_a_reused_plan_digest_still_finds_a_write_between_folds},
            {"a_change_of_any_bit_of_the_step_bytes_is_found", t_a_change_of_any_bit_of_the_step_bytes_is_found},
            {"a_change_of_any_bit_of_the_plan_is_found", t_a_change_of_any_bit_of_the_plan_is_found})
