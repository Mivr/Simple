#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    SAMPLE_LEN = 0x00A1B2C3u,
    SAMPLE_KIND = 2 * EV_SCOPE_KINDS + 77,
    SAMPLE_RESERVED = 0x5A5A,
    LEN_AT = 0,
    KIND_AT = 4,
    RESERVED_AT = 6,
    SEQ_AT = 8,
    CAUSE_AT = 16,
    TIME_AT = 24
};

static const uint64_t sample_seq = 0x0102030405060708u;
static const uint64_t sample_cause = 0x1112131415161718u;
static const int64_t sample_time = -1234567890123456;

static void put_fields(unsigned char *image) {
    uint32_t len = SAMPLE_LEN;
    uint16_t kind = SAMPLE_KIND;
    uint16_t reserved = SAMPLE_RESERVED;
    memcpy(image + LEN_AT, &len, sizeof len);
    memcpy(image + KIND_AT, &kind, sizeof kind);
    memcpy(image + RESERVED_AT, &reserved, sizeof reserved);
    memcpy(image + SEQ_AT, &sample_seq, sizeof sample_seq);
    memcpy(image + CAUSE_AT, &sample_cause, sizeof sample_cause);
    memcpy(image + TIME_AT, &sample_time, sizeof sample_time);
}

static void t_the_head_is_32_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(ev_head), 32);
    CHECK_EQ_U64(test, sizeof(ev_head), EV_HEAD_BYTES);
}

static void t_the_head_fields_sit_at_their_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(ev_head, len), LEN_AT);
    CHECK_EQ_U64(test, offsetof(ev_head, kind), KIND_AT);
    CHECK_EQ_U64(test, offsetof(ev_head, reserved), RESERVED_AT);
    CHECK_EQ_U64(test, offsetof(ev_head, seq), SEQ_AT);
    CHECK_EQ_U64(test, offsetof(ev_head, cause), CAUSE_AT);
    CHECK_EQ_U64(test, offsetof(ev_head, time_us), TIME_AT);
}

static void t_the_head_fields_have_their_widths(ctest_t *test) {
    ev_head head;
    CHECK_EQ_U64(test, sizeof head.len, 4);
    CHECK_EQ_U64(test, sizeof head.kind, 2);
    CHECK_EQ_U64(test, sizeof head.reserved, 2);
    CHECK_EQ_U64(test, sizeof head.seq, 8);
    CHECK_EQ_U64(test, sizeof head.cause, 8);
    CHECK_EQ_U64(test, sizeof head.time_us, 8);
}

static void t_a_head_copied_from_bytes_reads_each_field_at_its_offset(ctest_t *test) {
    unsigned char image[EV_HEAD_BYTES];
    ev_head head;
    memset(image, 0, sizeof image);
    put_fields(image);
    memcpy(&head, image, sizeof head);
    CHECK_EQ_U64(test, head.len, SAMPLE_LEN);
    CHECK_EQ_U64(test, head.kind, SAMPLE_KIND);
    CHECK_EQ_U64(test, head.reserved, SAMPLE_RESERVED);
    CHECK_EQ_U64(test, head.seq, sample_seq);
    CHECK_EQ_U64(test, head.cause, sample_cause);
    CHECK_EQ_I64(test, head.time_us, sample_time);
}

static void t_a_head_copied_to_bytes_has_no_byte_outside_its_fields(ctest_t *test) {
    unsigned char image[EV_HEAD_BYTES];
    unsigned char expected[EV_HEAD_BYTES];
    ev_head head;
    memset(&head, 0, sizeof head);
    head.len = SAMPLE_LEN;
    head.kind = SAMPLE_KIND;
    head.reserved = SAMPLE_RESERVED;
    head.seq = sample_seq;
    head.cause = sample_cause;
    head.time_us = sample_time;
    memset(image, 0xEE, sizeof image);
    memcpy(image, &head, sizeof head);
    memset(expected, 0, sizeof expected);
    put_fields(expected);
    CHECK_EQ_MEM(test, image, sizeof image, expected, sizeof expected);
}

static void t_the_limits_have_their_values(ctest_t *test) {
    CHECK_EQ_I64(test, EV_HEAD_BYTES, 32);
    CHECK_EQ_I64(test, EV_ALIGN, 8);
    CHECK_EQ_I64(test, EV_MAX_FIXED_BYTES, 256);
    CHECK_EQ_I64(test, EV_MAX_EVENT_BYTES, 65536);
    CHECK_EQ_I64(test, EV_MAX_PAYLOAD_BYTES, 65536 - 32);
    CHECK_EQ_I64(test, EV_BLOB_HASH_BYTES, 32);
}

static void t_the_limits_keep_payloads_aligned(ctest_t *test) {
    CHECK_EQ_I64(test, EV_HEAD_BYTES % EV_ALIGN, 0);
    CHECK_EQ_I64(test, EV_MAX_EVENT_BYTES % EV_ALIGN, 0);
    CHECK_EQ_I64(test, EV_MAX_PAYLOAD_BYTES % EV_ALIGN, 0);
    CHECK_EQ_I64(test, EV_MAX_FIXED_BYTES % EV_ALIGN, 0);
    CHECK(test, EV_MAX_FIXED_BYTES < EV_MAX_PAYLOAD_BYTES);
}

static void t_the_kind_scheme_has_its_values(ctest_t *test) {
    CHECK_EQ_I64(test, EV_SCOPE_KINDS, 4096);
    CHECK_EQ_I64(test, EV_SCOPE_SLOT, 14);
    CHECK_EQ_I64(test, EV_NO_KIND, 0xFFFF);
    CHECK_EQ_I64(test, EV_SCOPE_SLOT * EV_SCOPE_KINDS, 0xE000);
}

static void t_no_kind_is_above_every_kind_of_a_full_catalog(ctest_t *test) {
    uint16_t last_kind = (uint16_t)(15 * EV_SCOPE_KINDS + (EV_SCOPE_KINDS - 2));
    uint16_t no_kind = EV_NO_KIND;
    CHECK_EQ_U64(test, last_kind, 0xFFFE);
    CHECK(test, last_kind < no_kind);
    CHECK_EQ_U64(test, no_kind, UINT16_MAX);
}

static void t_time_is_unknown_only_at_int64_min(ctest_t *test) {
    static const int64_t known[] = {INT64_MIN + 1, -1, 0, 1, 1764633600000000, INT64_MAX};
    ev_head head;
    size_t index;
    memset(&head, 0, sizeof head);
    head.time_us = INT64_MIN;
    CHECK(test, !ev_time_known(&head));
    for (index = 0; index < sizeof known / sizeof known[0]; index++) {
        head.time_us = known[index];
        CHECK(test, ev_time_known(&head));
    }
}

static void t_time_known_reads_only_the_time(ctest_t *test) {
    ev_head head;
    memset(&head, 0xFF, sizeof head);
    head.time_us = INT64_MIN;
    CHECK(test, !ev_time_known(&head));
    memset(&head, 0, sizeof head);
    CHECK(test, ev_time_known(&head));
}

CTEST_SUITE("evcontract_head",
    {"the_head_is_32_bytes", t_the_head_is_32_bytes},
    {"the_head_fields_sit_at_their_offsets", t_the_head_fields_sit_at_their_offsets},
    {"the_head_fields_have_their_widths", t_the_head_fields_have_their_widths},
    {"a_head_copied_from_bytes_reads_each_field_at_its_offset", t_a_head_copied_from_bytes_reads_each_field_at_its_offset},
    {"a_head_copied_to_bytes_has_no_byte_outside_its_fields", t_a_head_copied_to_bytes_has_no_byte_outside_its_fields},
    {"the_limits_have_their_values", t_the_limits_have_their_values},
    {"the_limits_keep_payloads_aligned", t_the_limits_keep_payloads_aligned},
    {"the_kind_scheme_has_its_values", t_the_kind_scheme_has_its_values},
    {"no_kind_is_above_every_kind_of_a_full_catalog", t_no_kind_is_above_every_kind_of_a_full_catalog},
    {"time_is_unknown_only_at_int64_min", t_time_is_unknown_only_at_int64_min},
    {"time_known_reads_only_the_time", t_time_known_reads_only_the_time})
