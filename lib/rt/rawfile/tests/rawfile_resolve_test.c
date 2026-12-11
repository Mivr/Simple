#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_refkit.h"

static rawfile g_file;
static _Alignas(8) unsigned char g_payload[64];

static rawfile_rc resolve(rawfile_record *record) {
    return rawfile_resolve(&g_file, record, refkit_window(), RAWFILE_ORIGIN_WINDOW_BYTES);
}

static bool fails_unchanged(rawfile_record *record, rawfile_rc expected) {
    rawfile_record before;
    memcpy(&before, record, sizeof before);
    if (resolve(record) != expected) return false;
    return memcmp(&before, record, sizeof before) == 0;
}

static rawfile_record naming(const rawfile_record *copy, uint64_t origin_at, uint64_t seq, uint64_t place) {
    rawfile_record reference = refkit_reference(copy);
    reference.origin.offset = origin_at;
    reference.origin.seq = seq;
    reference.origin.crc = refkit_crc_at(origin_at);
    reference.head.time_us = (int64_t)(seq * 1000u);
    reference.group = place;
    reference.offset = place;
    return reference;
}

static rawfile_rc refer(const rawfile_record *copy, uint64_t origin_at, uint64_t seq, uint64_t place) {
    rawfile_record reference = naming(copy, origin_at, seq, place);
    return resolve(&reference);
}

static bool start(rawfile_record *copy) {
    return refkit_build(&g_file, 3) && refkit_received(&g_file, copy);
}

static void t_a_reference_resolves_to_its_origin_payload(ctest_t *test) {
    rawfile_record copy;
    rawfile_record before;
    rawfile_record reference;
    uint32_t index;
    CHECK(test, start(&copy));
    memcpy(&before, &copy, sizeof before);
    reference = refkit_reference(&copy);
    CHECK_EQ_U64(test, resolve(&copy), RAWFILE_OK);
    CHECK(test, copy.payload == refkit_window() + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES);
    CHECK_EQ_MEM(test, copy.payload, REFKIT_LEN, before.payload, REFKIT_LEN);
    before.payload = copy.payload;
    CHECK(test, memcmp(&before, &copy, sizeof before) == 0);
    memset(refkit_window(), 0, REFKIT_WINDOW_BYTES);
    CHECK_EQ_U64(test, resolve(&reference), RAWFILE_OK);
    CHECK(test, reference.payload == refkit_window() + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES);
    for (index = 0; index < REFKIT_LEN; index++) CHECK_EQ_U64(test, reference.payload[index], 7u + index);
}

static void t_a_reference_to_a_missing_origin_is_damage(ctest_t *test) {
    rawfile_record copy;
    rawfile_record reference;
    uint32_t used;
    CHECK(test, start(&copy));
    CHECK_EQ_U64(test, refer(&copy, 0, 1, REFKIT_GROUP_TWO), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, 56, 1, REFKIT_GROUP_TWO), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_FIRST_AT + 4, 1, REFKIT_GROUP_TWO), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, UINT64_MAX - 7u, 1, UINT64_MAX), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_FIRST_AT, 1, REFKIT_SECOND_AT), RAWFILE_OK);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_FIRST_AT, 1, REFKIT_SECOND_AT - 8u), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_GROUP_THREE, 3, REFKIT_GROUP_THREE), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_GROUP_THREE, 3, REFKIT_GROUP_THREE + 32u), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_GROUP_THREE, 3, REFKIT_GROUP_TWO), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_GROUP_THREE, 3, REFKIT_END), RAWFILE_OK);
    used = fixture_put_events(fixture_group_area(), 1024, 4, 1);
    CHECK(test, used == REFKIT_ORIGIN_BYTES && fixture_append_raw(fixture_group_area(), used));
    CHECK_EQ_U64(test, refer(&copy, REFKIT_END, 4, UINT64_MAX), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_GROUP_THREE, 3, UINT64_MAX), RAWFILE_OK);
    reference = naming(&copy, REFKIT_GROUP_THREE, 3, REFKIT_GROUP_TWO);
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
}

static void t_a_reference_to_a_short_origin_is_damage(ctest_t *test) {
    rawfile_record copy;
    rawfile_record reference;
    CHECK(test, start(&copy));
    reference = refkit_reference(&copy);
    reference.head.len = REFKIT_LEN + 8u;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference.head.len = REFKIT_LEN - 8u;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference.head.len = EV_MAX_PAYLOAD_BYTES + 1u;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
}

static rawfile_record reference_at(const rawfile_record *copy, uint64_t origin_at, uint16_t system, uint32_t len) {
    rawfile_record reference = naming(copy, origin_at, copy->origin.seq, REFKIT_END);
    reference.origin.system = system;
    reference.head.len = len;
    return reference;
}

static void t_a_reference_to_another_kind_of_record_is_damage(ctest_t *test) {
    rawfile_record copy;
    rawfile_record reference;
    CHECK(test, start(&copy));
    reference = reference_at(&copy, REFKIT_COMMIT_ONE_AT, REFKIT_SENDER, 0);
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_OPEN_AT, 0, 0);
    reference.origin.seq = 0;
    reference.head.time_us = 0;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference.payload = g_payload;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_GROUP_TWO, REFKIT_RECEIVER, REFKIT_COPY_BYTES - 48u);
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_FIRST_AT + 8u, REFKIT_SENDER, REFKIT_LEN);
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_FIRST_AT, REFKIT_SENDER + 2u, REFKIT_LEN);
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_FIRST_AT, REFKIT_SENDER, REFKIT_LEN + 1u);
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_FIRST_AT, REFKIT_SENDER, REFKIT_LEN);
    reference.origin.seq = 2;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_FIRST_AT, REFKIT_SENDER, REFKIT_LEN);
    reference.head.time_us += 1;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference = reference_at(&copy, REFKIT_FIRST_AT, REFKIT_SENDER, REFKIT_LEN);
    CHECK_EQ_U64(test, resolve(&reference), RAWFILE_OK);
}

static void t_a_reference_whose_crc_differs_is_damage(ctest_t *test) {
    rawfile_record copy;
    rawfile_record reference;
    CHECK(test, start(&copy));
    reference = refkit_reference(&copy);
    reference.origin.crc ^= 1u;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    reference.origin.crc ^= 0x80000000u;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    memcpy(g_payload, copy.payload, REFKIT_LEN);
    g_payload[REFKIT_LEN - 1u] ^= 1u;
    reference = copy;
    reference.payload = g_payload;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    g_payload[REFKIT_LEN - 1u] ^= 1u;
    g_payload[0] ^= 0x40u;
    CHECK_EQ_U64(test, fails_unchanged(&reference, RAWFILE_CORRUPT), true);
    g_payload[0] ^= 0x40u;
    reference.origin.crc = 0x12345678u;
    CHECK_EQ_U64(test, resolve(&reference), RAWFILE_OK);
}

static uint32_t poisoned_from(uint32_t from) {
    uint32_t index;
    for (index = from; index < REFKIT_WINDOW_BYTES; index++) {
        if (refkit_window()[index] != 0xA5) break;
    }
    return index;
}

static void t_resolve_reads_exactly_the_origin(ctest_t *test) {
    rawfile_record copy;
    CHECK(test, start(&copy));
    CHECK(test, refkit_truncate(REFKIT_SECOND_AT));
    copy.group = REFKIT_SECOND_AT;
    memset(refkit_window(), 0xA5, REFKIT_WINDOW_BYTES);
    CHECK_EQ_U64(test, resolve(&copy), RAWFILE_OK);
    CHECK_EQ_U64(test, poisoned_from(REFKIT_ORIGIN_BYTES), REFKIT_WINDOW_BYTES);
    CHECK_EQ_U64(test, copy.payload[0], 7);
    CHECK_EQ_U64(test, copy.payload[REFKIT_LEN - 1u], 7u + REFKIT_LEN - 1u);
    CHECK(test, refkit_truncate(REFKIT_SECOND_AT - 8u));
    copy.payload = refkit_window() + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES;
    CHECK_EQ_U64(test, fails_unchanged(&copy, RAWFILE_IO), true);
    memset(refkit_window(), 0xA5, REFKIT_WINDOW_BYTES);
    CHECK_EQ_U64(test, refer(&copy, 0, 1, REFKIT_GROUP_TWO), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, refer(&copy, REFKIT_FIRST_AT, 1, REFKIT_FIRST_AT + 64u), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, poisoned_from(0), REFKIT_WINDOW_BYTES);
}

static void t_an_origin_earlier_in_the_same_group_resolves(ctest_t *test) {
    rawfile_record copy;
    rawfile_record reference;
    CHECK(test, start(&copy));
    reference = naming(&copy, REFKIT_FIRST_AT, 1, REFKIT_SECOND_AT);
    reference.group = REFKIT_FIRST_AT;
    CHECK_EQ_U64(test, resolve(&reference), RAWFILE_OK);
    CHECK_EQ_U64(test, reference.payload[0], 7);
    reference = naming(&copy, REFKIT_SECOND_AT, 2, REFKIT_FIRST_AT);
    reference.group = REFKIT_FIRST_AT;
    CHECK_EQ_U64(test, resolve(&reference), RAWFILE_CORRUPT);
    reference = naming(&copy, REFKIT_FIRST_AT, 1, REFKIT_FIRST_AT);
    CHECK_EQ_U64(test, resolve(&reference), RAWFILE_CORRUPT);
}

static void t_a_port_failure_while_resolving_is_io(ctest_t *test) {
    rawfile_record copy;
    CHECK(test, start(&copy));
    CHECK(test, fixture_fault(SIMFS_FAULT_DIE, 1));
    CHECK(test, !fixture_append_raw(fixture_group_area(), 8));
    CHECK_EQ_U64(test, fails_unchanged(&copy, RAWFILE_IO), true);
    CHECK(test, simfs_revive(fixture_fs()));
    CHECK(test, refkit_truncate(REFKIT_FIRST_AT + 40u));
    CHECK_EQ_U64(test, fails_unchanged(&copy, RAWFILE_IO), true);
    CHECK(test, refkit_truncate(REFKIT_FIRST_AT));
    CHECK_EQ_U64(test, fails_unchanged(&copy, RAWFILE_IO), true);
}

static void t_resolve_refuses_a_small_or_unaligned_window(ctest_t *test) {
    rawfile_record copy;
    rawfile_record before;
    unsigned char *window = refkit_window();
    CHECK(test, start(&copy));
    memcpy(&before, &copy, sizeof before);
    CHECK_EQ_U64(test, rawfile_resolve(&g_file, &copy, window, RAWFILE_ORIGIN_WINDOW_BYTES - 1u), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_resolve(&g_file, &copy, window + 4, RAWFILE_ORIGIN_WINDOW_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_resolve(&g_file, &copy, NULL, RAWFILE_ORIGIN_WINDOW_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_resolve(NULL, &copy, window, RAWFILE_ORIGIN_WINDOW_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_resolve(&g_file, NULL, window, RAWFILE_ORIGIN_WINDOW_BYTES), RAWFILE_ARG);
    CHECK(test, memcmp(&before, &copy, sizeof before) == 0);
    copy.type = RAWFILE_EVENT;
    CHECK_EQ_U64(test, rawfile_resolve(&g_file, &copy, window, RAWFILE_ORIGIN_WINDOW_BYTES), RAWFILE_ARG);
    copy.type = RAWFILE_RECEIVED;
    CHECK_EQ_U64(test, rawfile_resolve(&g_file, &copy, window + 8, RAWFILE_ORIGIN_WINDOW_BYTES), RAWFILE_OK);
    CHECK(test, copy.payload == window + 8 + 48);
    CHECK_EQ_U64(test, RAWFILE_ORIGIN_WINDOW_BYTES, 65552);
    CHECK_EQ_U64(test, RAWFILE_REFERENCE_BYTES, 72);
}

static void t_resolve_on_a_closed_file_is_closed(ctest_t *test) {
    rawfile_record copy;
    CHECK(test, start(&copy));
    rawfile_close(&g_file);
    CHECK_EQ_U64(test, fails_unchanged(&copy, RAWFILE_CLOSED), true);
}

CTEST_SUITE("rawfile_resolve", {"a_reference_resolves_to_its_origin_payload", t_a_reference_resolves_to_its_origin_payload},
            {"a_reference_to_a_missing_origin_is_damage", t_a_reference_to_a_missing_origin_is_damage},
            {"a_reference_to_a_short_origin_is_damage", t_a_reference_to_a_short_origin_is_damage},
            {"a_reference_to_another_kind_of_record_is_damage", t_a_reference_to_another_kind_of_record_is_damage},
            {"a_reference_whose_crc_differs_is_damage", t_a_reference_whose_crc_differs_is_damage},
            {"resolve_reads_exactly_the_origin", t_resolve_reads_exactly_the_origin},
            {"an_origin_earlier_in_the_same_group_resolves", t_an_origin_earlier_in_the_same_group_resolves},
            {"a_port_failure_while_resolving_is_io", t_a_port_failure_while_resolving_is_io},
            {"resolve_refuses_a_small_or_unaligned_window", t_resolve_refuses_a_small_or_unaligned_window},
            {"resolve_on_a_closed_file_is_closed", t_resolve_on_a_closed_file_is_closed})
