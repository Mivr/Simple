#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdecl/evdecl.h"

static void t_step_refused_offsets_and_size_are_those_of_the_runtime_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(ev_step_refused), 32);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, at_seq), 0);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, origin_seq), 8);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, reason), 16);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, module), 18);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, kind), 20);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, emit_kind), 22);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, origin_system), 24);
    CHECK_EQ_U64(test, offsetof(ev_step_refused, reserved), 26);
    CHECK_EQ_U64(test, sizeof(((ev_step_refused *)0)->reserved), 6);
}

static void t_started_offsets_and_size_are_those_of_the_runtime_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(ev_started), 8);
    CHECK_EQ_U64(test, offsetof(ev_started, starts), 0);
}

static void t_an_emit_row_that_names_no_group_has_group_zero(ctest_t *test) {
    const ev_emit row = {.kind = 7, .most = 3, .entry = NULL};
    CHECK_EQ_U64(test, offsetof(ev_emit, most), 2);
    CHECK(test, offsetof(ev_emit, entry) < offsetof(ev_emit, group));
    CHECK_EQ_U64(test, offsetof(ev_emit, group_most), offsetof(ev_emit, group) + 2u);
    CHECK_EQ_U64(test, row.group, 0);
    CHECK_EQ_U64(test, row.group_most, 0);
}

static void t_step_refused_has_no_padding_so_its_bytes_are_all_declared(ctest_t *test) {
    ev_step_refused refused;
    unsigned char image[sizeof refused];
    memset(&refused, 0xEE, sizeof refused);
    refused.at_seq = 0x0102030405060708ull;
    refused.origin_seq = 0x1112131415161718ull;
    refused.reason = EV_REFUSED_SEAL_BROKEN;
    refused.module = 3;
    refused.kind = 4;
    refused.emit_kind = 5;
    refused.origin_system = 6;
    memset(refused.reserved, 0, sizeof refused.reserved);
    memcpy(image, &refused, sizeof image);
    CHECK_EQ_U64(test, image[16], 9);
    CHECK_EQ_U64(test, image[24], 6);
    for (size_t index = 26; index < sizeof image; index++) CHECK_EQ_U64(test, image[index], 0);
}

static void t_refusal_reasons_are_numbered_from_none_to_seal_broken(ctest_t *test) {
    CHECK_EQ_U64(test, EV_REFUSED_NONE, 0);
    CHECK_EQ_U64(test, EV_REFUSED_UNDECLARED_EMIT, 1);
    CHECK_EQ_U64(test, EV_REFUSED_TOO_MANY_EMITS, 2);
    CHECK_EQ_U64(test, EV_REFUSED_BAD_LENGTH, 3);
    CHECK_EQ_U64(test, EV_REFUSED_INVALID_EMIT, 4);
    CHECK_EQ_U64(test, EV_REFUSED_OPEN_RESERVATION, 5);
    CHECK_EQ_U64(test, EV_REFUSED_COMMIT_WITHOUT_RESERVE, 6);
    CHECK_EQ_U64(test, EV_REFUSED_OVER_BUDGET, 7);
    CHECK_EQ_U64(test, EV_REFUSED_STATE_CHANGED, 8);
}

static void t_blob_windows_is_ten_and_is_the_last_reason(ctest_t *test) {
    CHECK_EQ_U64(test, EV_REFUSED_SEAL_BROKEN, 9);
    CHECK_EQ_U64(test, EV_REFUSED_BLOB_WINDOWS, 10);
    CHECK_EQ_U64(test, ev_rt_step_refused_entry.fields[2].high, EV_REFUSED_BLOB_WINDOWS);
    CHECK_EQ_U64(test, ev_rt_step_refused_entry.fields[2].low, EV_REFUSED_UNDECLARED_EMIT);
}

static void t_scalar_role_border_use_and_tail_enums_have_their_declared_values(ctest_t *test) {
    CHECK_EQ_U64(test, EV_U8, 1);
    CHECK_EQ_U64(test, EV_U64, 4);
    CHECK_EQ_U64(test, EV_I8, 5);
    CHECK_EQ_U64(test, EV_I64, 8);
    CHECK_EQ_U64(test, EV_CHAR, 9);
    CHECK_EQ_U64(test, EV_PLAIN, 0);
    CHECK_EQ_U64(test, EV_TAIL_COUNT, 3);
    CHECK_EQ_U64(test, EV_INTERNAL, 1);
    CHECK_EQ_U64(test, EV_EXTERNAL, 2);
    CHECK_EQ_U64(test, EV_CONSUMED, 1);
    CHECK_EQ_U64(test, EV_RECORDED_ONLY, 2);
    CHECK_EQ_U64(test, EV_TAIL_NONE, 0);
    CHECK_EQ_U64(test, EV_TAIL_RECORDS, 2);
}

CTEST_SUITE("evdecl_layout",
    {"an_emit_row_that_names_no_group_has_group_zero", t_an_emit_row_that_names_no_group_has_group_zero},
    {"step_refused_offsets_and_size_are_those_of_the_runtime_catalog",
     t_step_refused_offsets_and_size_are_those_of_the_runtime_catalog},
    {"started_offsets_and_size_are_those_of_the_runtime_catalog", t_started_offsets_and_size_are_those_of_the_runtime_catalog},
    {"step_refused_has_no_padding_so_its_bytes_are_all_declared", t_step_refused_has_no_padding_so_its_bytes_are_all_declared},
    {"refusal_reasons_are_numbered_from_none_to_seal_broken", t_refusal_reasons_are_numbered_from_none_to_seal_broken},
    {"blob_windows_is_ten_and_is_the_last_reason", t_blob_windows_is_ten_and_is_the_last_reason},
    {"scalar_role_border_use_and_tail_enums_have_their_declared_values",
     t_scalar_role_border_use_and_tail_enums_have_their_declared_values})
