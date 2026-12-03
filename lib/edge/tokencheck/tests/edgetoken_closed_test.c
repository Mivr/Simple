#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tests/edgefx.h"

enum { VALUE_COUNT = 3, BITS_PER_BYTE = 8, FLIP_COUNT = 3, MARK_COUNT = 256 };

static const uint8_t changed_values[VALUE_COUNT] = {'A', '.', 0x00};

static const uint8_t age_flips[FLIP_COUNT] = {0x01, 0x80, 0xFF};

static signin_store g_original;

static bool defined_verdict(edgetoken_verdict_t verdict) {
    return (unsigned int)verdict <= EDGETOKEN_E_EMAIL && verdict != EDGETOKEN_E_ARG && verdict != EDGETOKEN_E_CLOCK &&
           verdict != EDGETOKEN_E_INTERNAL;
}

static size_t passes_with_one_byte_changed(edgefx_token_t token, uint8_t value) {
    core_str_t text = edgefx_token(token);
    size_t passes = 0;
    for (size_t index = 0; index < text.len; index++) {
        if ((uint8_t)text.ptr[index] == value) {
            continue;
        }
        edgefx_begin(token);
        edgefx_set_byte(index, (char)value);
        passes += edgefx_check_edit() == EDGETOKEN_OK || !edgefx_scratch_wiped();
    }
    return passes;
}

static void check_no_changed_byte_passes(ctest_t *test, edgefx_token_t token) {
    for (size_t value = 0; value < VALUE_COUNT; value++) {
        CHECK_EQ_U64(test, passes_with_one_byte_changed(token, changed_values[value]), 0);
    }
}

static void t_no_changed_byte_of_a_2048_bit_token_passes(ctest_t *test) {
    check_no_changed_byte_passes(test, EDGEFX_OK_2048);
}

static void t_no_changed_byte_of_a_4096_bit_token_passes(ctest_t *test) {
    check_no_changed_byte_passes(test, EDGEFX_OK_4096);
}

static void t_no_changed_byte_of_a_service_token_passes(ctest_t *test) {
    check_no_changed_byte_passes(test, EDGEFX_OK_SERVICE);
}

static void t_one_flipped_bit_anywhere_never_passes(ctest_t *test) {
    core_str_t text = edgefx_token(EDGEFX_OK_2048);
    size_t refusals = 0;
    for (size_t index = 0; index < text.len; index++) {
        edgefx_begin(EDGEFX_OK_2048);
        edgefx_set_byte(index, (char)(text.ptr[index] ^ (1 << (index % BITS_PER_BYTE))));
        refusals += edgefx_check_edit() != EDGETOKEN_OK;
    }
    CHECK_EQ_U64(test, refusals, text.len);
}

static void t_no_truncated_token_passes(ctest_t *test) {
    const edgefx_token_t tokens[] = {EDGEFX_OK_2048, EDGEFX_OK_4096, EDGEFX_OK_SERVICE, EDGEFX_OK_8192};
    size_t passes = 0;
    for (size_t which = 0; which < sizeof tokens / sizeof tokens[0]; which++) {
        core_str_t text = edgefx_token(tokens[which]);
        for (size_t len = 0; len < text.len; len++) {
            edgetoken_verdict_t verdict = edgefx_check((core_str_t){text.ptr, len}, EDGEFX_NOW);
            passes += verdict == EDGETOKEN_OK || !defined_verdict(verdict) || !edgefx_scratch_wiped();
        }
    }
    CHECK_EQ_U64(test, passes, 0);
}

static bool byte_signs(size_t offset) {
    size_t record = offsetof(signin_store, store) + offsetof(keyset_store_t, key);
    size_t kid_end = record + offsetof(keyset_key_t, kid) + strlen(edgefx_kid_2048);
    size_t issuer_end = offsetof(signin_store, issuer) + strlen(edgefx_issuer_host);
    if (offset < issuer_end) {
        return offset < offsetof(signin_store, reserved) || offset >= offsetof(signin_store, issuer);
    }
    if (offset < record || offset >= record + sizeof(keyset_key_t)) {
        return false;
    }
    return offset < record + offsetof(keyset_key_t, reserved) || offset >= record + offsetof(keyset_key_t, key) ||
           (offset >= record + offsetof(keyset_key_t, kid) && offset < kid_end);
}

static size_t record_changes_that_pass(uint8_t flip, bool signing_only) {
    signin_store *keys = edgefx_keys();
    size_t passes = 0;
    g_original = *keys;
    for (size_t offset = 0; offset < sizeof *keys; offset++) {
        edgetoken_verdict_t verdict;
        if (signing_only && !byte_signs(offset)) {
            continue;
        }
        ((uint8_t *)keys)[offset] ^= flip;
        verdict = edgefx_check_id(EDGEFX_OK_2048);
        passes += !defined_verdict(verdict) || !edgefx_scratch_wiped() || (signing_only && verdict == EDGETOKEN_OK);
        *keys = g_original;
    }
    return passes;
}

static void t_no_changed_byte_of_the_signing_record_or_issuer_passes(ctest_t *test) {
    CHECK_EQ_U64(test, record_changes_that_pass(0x01, true), 0);
    CHECK_EQ_U64(test, record_changes_that_pass(0x80, true), 0);
}

static void t_every_changed_byte_of_the_records_gives_a_defined_verdict(ctest_t *test) {
    CHECK_EQ_U64(test, record_changes_that_pass(0xFF, false), 0);
}

static void t_only_an_age_known_of_one_is_trusted(ctest_t *test) {
    signin_store *keys = edgefx_keys();
    size_t passes = 0;
    for (size_t mark = 0; mark < MARK_COUNT; mark++) {
        edgetoken_verdict_t verdict;
        keys->age_known = (uint8_t)mark;
        verdict = edgefx_check_id(EDGEFX_OK_2048);
        passes += verdict == EDGETOKEN_OK;
        CHECK(test, verdict == EDGETOKEN_OK || verdict == EDGETOKEN_E_NO_KEYS);
    }
    CHECK_EQ_U64(test, passes, 1);
    CHECK_EQ_U64(test, keys->age_known, MARK_COUNT - 1);
}

static size_t age_changes_judged_wrongly(uint8_t flip, size_t *trusted) {
    signin_store *keys = edgefx_keys();
    size_t wrong = 0;
    for (size_t offset = 0; offset < sizeof keys->age_s; offset++) {
        edgetoken_verdict_t verdict;
        keys->age_s = EDGEFX_AGE;
        ((uint8_t *)&keys->age_s)[offset] ^= flip;
        verdict = edgefx_check_id(EDGEFX_OK_2048);
        *trusted += verdict == EDGETOKEN_OK;
        wrong += verdict != (keys->age_s < (uint32_t)EDGETOKEN_KEYS_MAX_AGE_S ? EDGETOKEN_OK : EDGETOKEN_E_NO_KEYS);
    }
    keys->age_s = EDGEFX_AGE;
    return wrong;
}

static void t_a_changed_age_is_trusted_only_below_a_day(ctest_t *test) {
    size_t trusted = 0;
    for (size_t flip = 0; flip < FLIP_COUNT; flip++) {
        CHECK_EQ_U64(test, age_changes_judged_wrongly(age_flips[flip], &trusted), 0);
    }
    CHECK(test, trusted > 0);
    CHECK(test, trusted < FLIP_COUNT * sizeof edgefx_keys()->age_s);
}

static void t_records_of_extreme_values_never_pass_or_crash(ctest_t *test) {
    signin_store *keys = edgefx_keys();
    memset(keys, 0xFF, sizeof *keys);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    edgefx_fill_store(keys);
    memset(&keys->store.key, 0xFF, sizeof keys->store.key);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_KID_UNKNOWN);
    memset(keys, 0, sizeof *keys);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    CHECK(test, edgefx_scratch_wiped());
}

CTEST_SUITE("edgetoken_closed", {"no_changed_byte_of_a_2048_bit_token_passes", t_no_changed_byte_of_a_2048_bit_token_passes},
            {"no_changed_byte_of_a_4096_bit_token_passes", t_no_changed_byte_of_a_4096_bit_token_passes},
            {"no_changed_byte_of_a_service_token_passes", t_no_changed_byte_of_a_service_token_passes},
            {"one_flipped_bit_anywhere_never_passes", t_one_flipped_bit_anywhere_never_passes},
            {"no_truncated_token_passes", t_no_truncated_token_passes},
            {"no_changed_byte_of_the_signing_record_or_issuer_passes",
             t_no_changed_byte_of_the_signing_record_or_issuer_passes},
            {"every_changed_byte_of_the_records_gives_a_defined_verdict",
             t_every_changed_byte_of_the_records_gives_a_defined_verdict},
            {"only_an_age_known_of_one_is_trusted", t_only_an_age_known_of_one_is_trusted},
            {"a_changed_age_is_trusted_only_below_a_day", t_a_changed_age_is_trusted_only_below_a_day},
            {"records_of_extreme_values_never_pass_or_crash", t_records_of_extreme_values_never_pass_or_crash})
