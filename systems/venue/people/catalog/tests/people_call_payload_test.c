#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/people/catalog/people_catalog.h"

static unsigned char payload[5000];

static call_request good_call(void) {
    call_request call = {0};
    call.ticket.caller = CALL_CALLER_PERSON;
    call.address.system = 1;
    call.address.slot = 2;
    return call;
}

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_update(uint32_t person, uint8_t name_given, uint8_t email_given, uint16_t name) {
    people_update update = {.call = good_call(), .person = person, .name_bytes = name, .name_given = name_given,
                            .email_given = email_given};
    return judge(&people_update_entry, &update, sizeof update, sizeof update + name);
}

static evcat_validity judge_answered(uint8_t outcome, uint8_t reason, uint8_t include_removed, uint16_t text) {
    people_answered answered = {.call = good_call(), .text_bytes = text, .outcome = outcome, .reason = reason,
                                .include_removed = include_removed};
    return judge(&people_answered_entry, &answered, sizeof answered, sizeof answered + text);
}

static void t_add_text_lengths_at_their_edges(ctest_t *test) {
    people_add add = {.call = good_call(), .name_bytes = 64, .email_bytes = 64};
    CHECK_EQ_I64(test, judge(&people_add_entry, &add, sizeof add, sizeof add + 128), EVCAT_VALID);
    add.name_bytes = 65;
    CHECK(test, judge(&people_add_entry, &add, sizeof add, sizeof add + 129) != EVCAT_VALID);
    add.name_bytes = 0;
    add.email_bytes = 0;
    CHECK_EQ_I64(test, judge(&people_add_entry, &add, sizeof add, sizeof add), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&people_add_entry, &add, sizeof add, sizeof add + 1), EVCAT_TAIL_MISMATCH);
}

static void t_update_person_is_one_or_more(ctest_t *test) {
    CHECK_EQ_I64(test, judge_update(0, 1, 0, 3), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_update(1, 1, 0, 3), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_update(UINT32_MAX, 1, 0, 3), EVCAT_VALID);
}

static void t_update_given_flags_are_zero_or_one(ctest_t *test) {
    CHECK_EQ_I64(test, judge_update(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_update(1, 1, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_update(1, 2, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_update(1, 0, 2, 0), EVCAT_OUT_OF_RANGE);
}

static void t_remove_person_is_one_or_more(ctest_t *test) {
    people_remove remove = {.call = good_call(), .person = 0};
    CHECK_EQ_I64(test, judge(&people_remove_entry, &remove, sizeof remove, sizeof remove), EVCAT_OUT_OF_RANGE);
    remove.person = UINT32_MAX;
    CHECK_EQ_I64(test, judge(&people_remove_entry, &remove, sizeof remove, sizeof remove), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&people_remove_entry, &remove, sizeof remove, sizeof remove + 1), EVCAT_LONG);
}

static void t_the_call_prefix_is_range_checked_in_every_request(ctest_t *test) {
    people_remove remove = {.call = good_call(), .person = 1};
    remove.call.ticket.tool = 160;
    CHECK_EQ_I64(test, judge(&people_remove_entry, &remove, sizeof remove, sizeof remove), EVCAT_OUT_OF_RANGE);
    remove.call = good_call();
    remove.call.ticket.caller = 0;
    CHECK_EQ_I64(test, judge(&people_remove_entry, &remove, sizeof remove, sizeof remove), EVCAT_OUT_OF_RANGE);
    remove.call = good_call();
    remove.call.address.slot = 6;
    CHECK_EQ_I64(test, judge(&people_remove_entry, &remove, sizeof remove, sizeof remove), EVCAT_OUT_OF_RANGE);
    remove.call = good_call();
    remove.call.address.system = 17;
    CHECK_EQ_I64(test, judge(&people_remove_entry, &remove, sizeof remove, sizeof remove), EVCAT_OUT_OF_RANGE);
}

static void t_answered_outcome_and_reason_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(0, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(5, 7, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(6, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(4, 8, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_answered_include_removed_is_zero_or_one(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(1, 0, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(1, 0, 2, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(1, 0, UINT8_MAX, 0), EVCAT_OUT_OF_RANGE);
}

static void t_answered_text_is_at_most_4096_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(5, 0, 0, 4096), EVCAT_VALID);
    CHECK(test, judge_answered(5, 0, 0, 4097) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(5, 0, 0, 1), EVCAT_VALID);
}

static void t_answered_reserved_byte_must_be_zero(ctest_t *test) {
    people_answered answered = {.call = good_call(), .outcome = 1};
    CHECK_EQ_I64(test, judge(&people_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_VALID);
    answered.reserved = 1;
    CHECK_EQ_I64(test, judge(&people_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_NOT_ZERO);
}

CTEST_SUITE("people_call_payload",
            {"add_text_lengths_at_their_edges", t_add_text_lengths_at_their_edges},
            {"update_person_is_one_or_more", t_update_person_is_one_or_more},
            {"update_given_flags_are_zero_or_one", t_update_given_flags_are_zero_or_one},
            {"remove_person_is_one_or_more", t_remove_person_is_one_or_more},
            {"the_call_prefix_is_range_checked_in_every_request", t_the_call_prefix_is_range_checked_in_every_request},
            {"answered_outcome_and_reason_ranges", t_answered_outcome_and_reason_ranges},
            {"answered_include_removed_is_zero_or_one", t_answered_include_removed_is_zero_or_one},
            {"answered_text_is_at_most_4096_bytes", t_answered_text_is_at_most_4096_bytes},
            {"answered_reserved_byte_must_be_zero", t_answered_reserved_byte_must_be_zero})
