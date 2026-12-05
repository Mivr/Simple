#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/flip.h"

enum { HALF_SLOTS = 1 << 20, HALF_TRIES = 1 << 19, LONGEST = 48, WORD = 8 };

static uint32_t slot_half[HALF_SLOTS];
static uint32_t slot_value[HALF_SLOTS];

static uint32_t tried;

static const uint32_t sampled_near[] = {0, 1, 2, 10, 15, 16, 17, 18, 19, 20};
static const uint32_t sampled_far[] = {0, 7, 8, 9, 10, 11, 12};

static uint32_t missed_bits(lab_kit *kit, flip_change change) {
    uint32_t missed = 0;
    for (change.state = 0; change.state < FLIP_STATES; change.state++) {
        for (uint32_t bit = 0; bit < flip_states[change.state].count * 8u; bit++) {
            change.offset = bit / 8u;
            if (flip_owned_by_the_fold(&change)) continue;
            tried++;
            if (!flip_refused(kit, &change, (unsigned char)(1u << (bit % 8u)))) missed++;
        }
    }
    return missed;
}

static uint32_t missed_values(lab_kit *kit, flip_change change, const uint32_t *offsets, uint32_t count) {
    uint32_t missed = 0;
    for (uint32_t sample = 0; sample < count; sample++) {
        change.offset = offsets[sample];
        for (uint32_t mask = 1; mask <= UINT8_MAX; mask++) {
            tried++;
            if (!flip_refused(kit, &change, (unsigned char)mask)) missed++;
        }
    }
    return missed;
}

static uint32_t missed_byte_values(lab_kit *kit, flip_change change) {
    uint32_t missed = 0;
    change.state = FLIP_NEAR_STATE;
    missed += missed_values(kit, change, sampled_near, sizeof sampled_near / sizeof sampled_near[0]);
    change.state = FLIP_FAR_STATE;
    return missed + missed_values(kit, change, sampled_far, sizeof sampled_far / sizeof sampled_far[0]);
}

static void t_a_change_of_any_bit_of_any_state_is_found(ctest_t *test) {
    lab_kit *kit = flip_open();
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    tried = 0;
    CHECK_EQ_U64(test, missed_bits(kit, flip_by_handler()), 0);
    CHECK_EQ_U64(test, tried, (2u * FLIP_KEEP_BYTES + FLIP_FAR_BYTES) * 8u);
    tried = 0;
    CHECK_EQ_U64(test, missed_bits(kit, flip_by_fold()), 0);
    CHECK_EQ_U64(test, tried, (2u * FLIP_KEEP_BYTES + FLIP_FAR_BYTES - FLIP_OWNED_BYTES) * 8u);
}

static void t_a_change_of_any_value_of_a_sampled_byte_is_found(ctest_t *test) {
    lab_kit *kit = flip_open();
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    tried = 0;
    CHECK_EQ_U64(test, missed_byte_values(kit, flip_by_handler()), 0);
    CHECK_EQ_U64(test, missed_byte_values(kit, flip_by_fold()), 0);
    CHECK_EQ_U64(test, tried, 2u * UINT8_MAX * (sizeof sampled_near / sizeof sampled_near[0] + sizeof sampled_far / sizeof sampled_far[0]));
}

static void t_a_fold_writing_its_own_selector_is_not_refused(ctest_t *test) {
    lab_kit *kit = flip_open();
    flip_change change = flip_by_fold();
    change.state = FLIP_NEAR_STATE;
    for (change.offset = FLIP_OWNED_AT; change.offset < FLIP_OWNED_AT + FLIP_OWNED_BYTES; change.offset++) {
        flip_arm(kit, &change);
        change.edit->image[change.offset] ^= 0xFFu;
        CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
        CHECK_EQ_U64(test, flip_states[FLIP_NEAR_STATE].bytes[change.offset], flip_initial_byte(FLIP_NEAR_STATE, change.offset) ^ 0xFFu);
    }
}

static void t_an_unchanged_state_is_not_refused(ctest_t *test) {
    lab_kit *kit = flip_open();
    flip_change handler = flip_by_handler();
    flip_change fold = flip_by_fold();
    for (handler.state = 0; handler.state < FLIP_STATES; handler.state++) {
        fold.state = handler.state;
        flip_arm(kit, &handler);
        CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
        flip_arm(kit, &fold);
        CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    }
}

static uint64_t word_at(const unsigned char *bytes, uint32_t index) {
    uint64_t word;
    memcpy(&word, bytes + index * WORD, sizeof word);
    return word;
}

static void put_word(unsigned char *bytes, uint32_t index, uint64_t word) {
    memcpy(bytes + index * WORD, &word, sizeof word);
}

static void t_swapped_words_are_found(ctest_t *test) {
    lab_kit *kit = flip_open();
    flip_change change = flip_by_handler();
    unsigned char *image = change.edit->image;
    change.state = FLIP_LATE_STATE;
    flip_arm(kit, &change);
    CHECK(test, word_at(image, 0) != word_at(image, 1));
    put_word(image, 0, word_at(flip_states[FLIP_LATE_STATE].bytes, 1));
    put_word(image, 1, word_at(flip_states[FLIP_LATE_STATE].bytes, 0));
    CHECK(test, flip_refused_by(kit, kit_run(kit), FLIP_HAND_INSTANCE));
}

static void t_a_moved_word_is_found(ctest_t *test) {
    lab_kit *kit = flip_open();
    flip_change change = flip_by_handler();
    unsigned char *state = flip_states[FLIP_LATE_STATE].bytes;
    change.state = FLIP_LATE_STATE;
    flip_arm(kit, &change);
    memset(state, 0, FLIP_KEEP_BYTES);
    put_word(state, 0, 0x0123456789ABCDEFu);
    memset(change.edit->image, 0, FLIP_KEEP_BYTES);
    put_word(change.edit->image, 1, 0x0123456789ABCDEFu);
    CHECK(test, flip_refused_by(kit, kit_run(kit), FLIP_HAND_INSTANCE));
}

static bool cancelling_pair_refused(lab_kit *kit, uint64_t first_delta, uint64_t second_delta) {
    flip_change change = flip_by_handler();
    unsigned char *image = change.edit->image;
    change.state = FLIP_LATE_STATE;
    flip_arm(kit, &change);
    put_word(image, 0, word_at(image, 0) + first_delta);
    put_word(image, 1, word_at(image, 1) + second_delta);
    return flip_refused_by(kit, kit_run(kit), FLIP_HAND_INSTANCE);
}

static void t_two_changes_that_cancel_in_a_sum_are_found(ctest_t *test) {
    lab_kit *kit = flip_open();
    uint64_t top = (uint64_t)1 << 63;
    CHECK(test, cancelling_pair_refused(kit, 1, UINT64_MAX));
    CHECK(test, cancelling_pair_refused(kit, 0x1000, (uint64_t)0 - 0x1000u));
    CHECK(test, cancelling_pair_refused(kit, top, top));
}

static void t_a_change_of_only_the_length_is_found(ctest_t *test) {
    static const unsigned char zeros[LONGEST + WORD];
    uint32_t missed = 0;
    for (uint32_t shorter = 0; shorter <= LONGEST; shorter++) {
        for (uint32_t longer = shorter + 1u; longer <= LONGEST + WORD; longer++) {
            if (evstep_word_digest(zeros, shorter) == evstep_word_digest(zeros, longer)) missed++;
        }
    }
    CHECK_EQ_U64(test, missed, 0);
}

static uint64_t far_word_of(uint32_t value) {
    return (uint64_t)value * 0x9E3779B97F4A7C15u;
}

static uint64_t far_digest(const lab_kit *kit, uint32_t value, const unsigned char *owned) {
    put_word(flip_states[FLIP_FAR_STATE].bytes, 0, far_word_of(value));
    return evstep_states_digest(&kit->plan, owned, owned == NULL ? 0 : FLIP_OWNED_BYTES);
}

static uint32_t free_slot(uint64_t digest) {
    uint32_t slot = (uint32_t)digest & (HALF_SLOTS - 1u);
    while (slot_value[slot] != 0 && slot_half[slot] != (uint32_t)digest) slot = (slot + 1u) & (HALF_SLOTS - 1u);
    return slot;
}

static bool low_half_pair(const lab_kit *kit, const unsigned char *owned, uint64_t *pair) {
    memset(slot_value, 0, sizeof slot_value);
    for (uint32_t value = 1; value <= HALF_TRIES; value++) {
        uint64_t digest = far_digest(kit, value, owned);
        uint32_t slot = free_slot(digest);
        if (slot_value[slot] != 0) {
            pair[0] = far_word_of(slot_value[slot]);
            pair[1] = far_word_of(value);
            return true;
        }
        slot_half[slot] = (uint32_t)digest;
        slot_value[slot] = value;
    }
    return false;
}

static void low_half_refused(ctest_t *test, flip_change change, const unsigned char *owned) {
    lab_kit *kit = flip_open();
    uint64_t pair[2] = {0, 0};
    uint64_t digests[2];
    CHECK(test, low_half_pair(kit, owned, pair));
    for (uint32_t index = 0; index < 2; index++) {
        put_word(flip_states[FLIP_FAR_STATE].bytes, 0, pair[index]);
        digests[index] = evstep_states_digest(&kit->plan, owned, owned == NULL ? 0 : FLIP_OWNED_BYTES);
    }
    CHECK_EQ_U64(test, (uint32_t)digests[0], (uint32_t)digests[1]);
    CHECK(test, digests[0] != digests[1]);
    change.state = FLIP_FAR_STATE;
    flip_arm(kit, &change);
    put_word(flip_states[FLIP_FAR_STATE].bytes, 0, pair[0]);
    put_word(change.edit->image, 0, pair[1]);
    CHECK(test, flip_refused_by(kit, kit_run(kit), change.instance));
}

static void t_a_change_that_keeps_the_low_half_of_the_digest_is_found(ctest_t *test) {
    low_half_refused(test, flip_by_handler(), NULL);
    low_half_refused(test, flip_by_fold(), flip_states[FLIP_NEAR_STATE].bytes + FLIP_OWNED_AT);
}

CTEST_SUITE("evstep_digest", {"a_change_of_any_bit_of_any_state_is_found", t_a_change_of_any_bit_of_any_state_is_found},
            {"a_change_of_any_value_of_a_sampled_byte_is_found", t_a_change_of_any_value_of_a_sampled_byte_is_found},
            {"a_fold_writing_its_own_selector_is_not_refused", t_a_fold_writing_its_own_selector_is_not_refused},
            {"an_unchanged_state_is_not_refused", t_an_unchanged_state_is_not_refused},
            {"swapped_words_are_found", t_swapped_words_are_found}, {"a_moved_word_is_found", t_a_moved_word_is_found},
            {"two_changes_that_cancel_in_a_sum_are_found", t_two_changes_that_cancel_in_a_sum_are_found},
            {"a_change_of_only_the_length_is_found", t_a_change_of_only_the_length_is_found},
            {"a_change_that_keeps_the_low_half_of_the_digest_is_found",
             t_a_change_that_keeps_the_low_half_of_the_digest_is_found})
