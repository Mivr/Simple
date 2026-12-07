#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

static lab_kit *run_act(uint16_t act, evstep_rc expected, ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    CHECK_EQ_I64(test, kit_act(kit, act, 0), expected);
    return kit;
}

static void expect_invalid(ctest_t *test, const lab_kit *kit, uint16_t emit_kind) {
    ev_step_refused want = expect_want(EV_REFUSED_INVALID_EMIT, PROBE_GO, emit_kind);
    expect_refusal(test, kit, &want);
}

static void t_tail_that_breaks_the_layout_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_TAIL_MISMATCH, EVSTEP_REFUSED, test);
    expect_invalid(test, kit, PROBE_FIRST);
}

static void t_tail_that_matches_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_TAIL_MATCH, EVSTEP_DONE, test);
    expect_done(test, kit, 2);
}

static void t_value_out_of_range_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_OUT_OF_RANGE, EVSTEP_REFUSED, test);
    expect_invalid(test, kit, PROBE_SECOND);
}

static void t_value_in_range_twin_runs(ctest_t *test) {
    lab_kit *kit = run_act(GO_IN_RANGE, EVSTEP_DONE, test);
    expect_done(test, kit, 2);
}

static void t_non_zero_reserved_field_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_RESERVED_SET, EVSTEP_REFUSED, test);
    expect_invalid(test, kit, PROBE_SECOND);
}

static void t_non_zero_padding_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_PADDING_SET, EVSTEP_REFUSED, test);
    expect_invalid(test, kit, PROBE_FIRST);
}

static void t_write_after_commit_that_breaks_the_record_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_WRITE_AFTER_COMMIT, EVSTEP_REFUSED, test);
    expect_invalid(test, kit, PROBE_SECOND);
}

static void t_write_into_the_own_head_is_refused(ctest_t *test) {
    lab_kit *kit = run_act(GO_HEAD_TAMPER, EVSTEP_REFUSED, test);
    expect_invalid(test, kit, PROBE_SECOND);
}

static void put_le(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static void expected_refusal_record(unsigned char *bytes, uint64_t at_seq, uint16_t module, uint16_t kind) {
    uint64_t time_bits;
    memcpy(&time_bits, &kit_time, sizeof time_bits);
    memset(bytes, 0, EV_STEP_REFUSAL_BYTES);
    put_le(bytes + 4, EV_STEP_REFUSAL_BYTES, 4);
    put_le(bytes + 8, LAB_SYSTEM + 1u, 2);
    bytes[10] = RAWFILE_EVENT;
    put_le(bytes + 16, 32, 4);
    put_le(bytes + 20, EV_KIND_STEP_REFUSED, 2);
    put_le(bytes + 24, KIT_SEQ + 1u, 8);
    put_le(bytes + 32, KIT_SEQ, 8);
    put_le(bytes + 40, time_bits, 8);
    put_le(bytes + 48, at_seq, 8);
    put_le(bytes + 64, EV_REFUSED_UNDECLARED_EMIT, 2);
    put_le(bytes + 66, module, 2);
    put_le(bytes + 68, kind, 2);
    put_le(bytes + 70, PROBE_STRAY, 2);
    put_le(bytes, rawfile_crc32c(bytes + 4, EV_STEP_REFUSAL_BYTES - 4u), 4);
}

static void t_refusal_record_bytes_are_pinned(ctest_t *test) {
    static const unsigned char script[] = {0, 1, 2, 1, 2, 3, 12};
    probe_go order = {.act = GO_SCRIPT, .arg = 0, .script_bytes = sizeof script, .reserved = 0};
    unsigned char expected[EV_STEP_REFUSAL_BYTES];
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    uint32_t input_bytes = EV_RECORD_EVENT_OVERHEAD + 16u;
    expected_refusal_record(expected, KIT_SEQ + 1u, ACT_INSTANCE, PROBE_FIRST);
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->area.used, input_bytes + EV_STEP_REFUSAL_BYTES);
    CHECK_EQ_MEM(test, kit->area.bytes + input_bytes, EV_STEP_REFUSAL_BYTES, expected, sizeof expected);
    CHECK(test, kit_refused_cleanly(kit));
}

static void t_routed_refusal_names_its_origin(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    ev_step_refused want = expect_want(EV_REFUSED_TOO_MANY_EMITS, LAB_NOTE, PROBE_SECOND);
    want.origin_seq = 17;
    want.origin_system = POST_SYSTEM + 1u;
    kit_routed(kit, NOTE_TWICE, 17);
    kit->input.head.time_us = INT64_MIN;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    expect_refusal(test, kit, &want);
    CHECK_EQ_U64(test, kit->area.bytes[10], RAWFILE_RECEIVED);
}

static void t_routed_twin_runs(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    kit_routed(kit, NOTE_TWICE - 1u, 17);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    expect_done(test, kit, 2);
}

static void t_cut_back_zeroes_the_refused_work(ctest_t *test) {
    static const unsigned char script[] = {1, 9, 9, 3, 1, 8, 8, 3, 0, 1, 0, 1, 2, 3, 12};
    probe_go order = {.act = GO_SCRIPT, .arg = 0, .script_bytes = sizeof script, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    ev_step_refused want = expect_want(EV_REFUSED_UNDECLARED_EMIT, PROBE_FIRST, PROBE_STRAY);
    want.at_seq = KIT_SEQ + 3u;
    kit->area.used = 128;
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->result.start, 128);
    expect_refusal(test, kit, &want);
    CHECK(test, kit_zero_from(kit, 0) == false);
    CHECK(test, kit_zero_from(kit, kit->area.used));
}

CTEST_SUITE("evstep_return", {"tail_that_breaks_the_layout_is_refused", t_tail_that_breaks_the_layout_is_refused},
            {"tail_that_matches_twin_runs", t_tail_that_matches_twin_runs},
            {"value_out_of_range_is_refused", t_value_out_of_range_is_refused},
            {"value_in_range_twin_runs", t_value_in_range_twin_runs},
            {"non_zero_reserved_field_is_refused", t_non_zero_reserved_field_is_refused},
            {"non_zero_padding_is_refused", t_non_zero_padding_is_refused},
            {"write_after_commit_that_breaks_the_record_is_refused",
             t_write_after_commit_that_breaks_the_record_is_refused},
            {"write_into_the_own_head_is_refused", t_write_into_the_own_head_is_refused},
            {"refusal_record_bytes_are_pinned", t_refusal_record_bytes_are_pinned},
            {"routed_refusal_names_its_origin", t_routed_refusal_names_its_origin},
            {"routed_twin_runs", t_routed_twin_runs},
            {"cut_back_zeroes_the_refused_work", t_cut_back_zeroes_the_refused_work})
