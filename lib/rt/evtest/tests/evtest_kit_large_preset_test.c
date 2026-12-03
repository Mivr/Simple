#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/large_fixture.h"

enum {
    JOURNAL_BYTES = 262144,
    HEAD_BYTES = 40,
    TABLE_SELECTOR = 1,
    PRESET_KIND = 0xFFFF,
    PATTERN_SCRAMBLE = 0xC3,
    FOLD_AT = 5,
    DELIVER_AT = 11,
    EDIT_ROUND = 8
};

static evtest_kit kit;
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char huge_journal[EV_MAX_STATE_BYTES + 64];
static large_table pattern;
static large_table expected;
static large_table before;

static void fill_pattern(void) {
    for (uint32_t index = 0; index < LARGE_STATE_BYTES; index++) {
        pattern.bytes[index] = (unsigned char)(index * 7u + 3u);
    }
    expected = pattern;
}

static bool open_with_preset(void) {
    fill_pattern();
    if (!large_open(&kit, journal, sizeof journal)) return false;
    return evtest_kit_preset(&kit, "large.table", pattern.bytes, sizeof pattern.bytes) == EVTEST_OK;
}

static bool state_is(const large_table *want) {
    const large_table *table = large_table_of(&kit.bench);
    return table != NULL && memcmp(table, want, sizeof *want) == 0;
}

static void put_le(unsigned char *bytes, uint64_t value, uint32_t width) {
    for (uint32_t index = 0; index < width; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static void edit_journal(unsigned char *place, uint32_t bytes, uint16_t kind, uint32_t len) {
    uint32_t used = HEAD_BYTES + len;
    memset(place, 0, HEAD_BYTES);
    put_le(place, kind, 2);
    put_le(place + 2, kind == PRESET_KIND ? TABLE_SELECTOR : 0u, 2);
    put_le(place + 4, len, 4);
    kit.journal_used = used <= bytes ? used : bytes;
}

static void t_a_preset_larger_than_an_event_refolds(ctest_t *test) {
    CHECK(test, open_with_preset());
    CHECK_EQ_I64(test, large_fold_bump(&kit, FOLD_AT), EVTEST_OK);
    expected.bytes[FOLD_AT]++;
    memset(&large_state, PATTERN_SCRAMBLE, sizeof large_state);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK(test, state_is(&expected));
}

static void t_a_refused_delivery_after_a_large_preset_refolds_not_spoiled(ctest_t *test) {
    CHECK(test, open_with_preset());
    CHECK_EQ_I64(test, large_deliver_go(&kit, LARGE_ACT_WRITE_STATE, DELIVER_AT), EVTEST_REFUSED);
    CHECK(test, !evtest_kit_spoiled(&kit));
    CHECK(test, state_is(&pattern));
    CHECK_EQ_I64(test, large_deliver_go(&kit, LARGE_ACT_BUMP, DELIVER_AT), EVTEST_OK);
}

static void t_outputs_after_a_large_preset_are_folded_once(ctest_t *test) {
    CHECK(test, open_with_preset());
    CHECK_EQ_I64(test, large_step_go(&kit, LARGE_ACT_BUMP, FOLD_AT), EVTEST_OK);
    expected.bytes[FOLD_AT]++;
    CHECK(test, state_is(&expected));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK(test, state_is(&expected));
}

static void t_a_delivery_after_a_large_preset_is_folded_once(ctest_t *test) {
    large_go order = {.act = LARGE_ACT_BUMP, .position = DELIVER_AT};
    evtest_event event = large_event(LARGE_GO, &order, sizeof order);
    CHECK(test, open_with_preset());
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    expected.bytes[DELIVER_AT]++;
    CHECK(test, state_is(&expected));
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
    CHECK(test, state_is(&expected));
}

static void t_a_start_after_a_large_preset_steps(ctest_t *test) {
    CHECK(test, open_with_preset());
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, LARGE_TIME), EVTEST_OK);
    CHECK(test, state_is(&pattern));
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_a_preset_entry_past_the_state_cap_does_not_read_back(ctest_t *test) {
    fill_pattern();
    CHECK(test, large_open(&kit, huge_journal, sizeof huge_journal));
    memcpy(&large_state, &pattern, sizeof pattern);
    before = large_state;
    edit_journal(huge_journal, sizeof huge_journal, PRESET_KIND, EV_MAX_STATE_BYTES + EDIT_ROUND);
    CHECK_EQ_U64(test, kit.journal_used, HEAD_BYTES + EV_MAX_STATE_BYTES + EDIT_ROUND);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK(test, state_is(&before));
}

static void t_an_event_entry_past_the_payload_cap_still_does_not_read_back(ctest_t *test) {
    fill_pattern();
    CHECK(test, large_open(&kit, journal, sizeof journal));
    memcpy(&large_state, &pattern, sizeof pattern);
    before = large_state;
    edit_journal(journal, sizeof journal, LARGE_BUMP, EV_MAX_PAYLOAD_BYTES + EDIT_ROUND);
    CHECK_EQ_U64(test, kit.journal_used, HEAD_BYTES + EV_MAX_PAYLOAD_BYTES + EDIT_ROUND);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK(test, state_is(&before));
}

CTEST_SUITE("kit_large_preset",
            {"a_preset_larger_than_an_event_refolds", t_a_preset_larger_than_an_event_refolds},
            {"a_refused_delivery_after_a_large_preset_refolds_not_spoiled",
             t_a_refused_delivery_after_a_large_preset_refolds_not_spoiled},
            {"outputs_after_a_large_preset_are_folded_once", t_outputs_after_a_large_preset_are_folded_once},
            {"a_delivery_after_a_large_preset_is_folded_once", t_a_delivery_after_a_large_preset_is_folded_once},
            {"a_start_after_a_large_preset_steps", t_a_start_after_a_large_preset_steps},
            {"a_preset_entry_past_the_state_cap_does_not_read_back",
             t_a_preset_entry_past_the_state_cap_does_not_read_back},
            {"an_event_entry_past_the_payload_cap_still_does_not_read_back",
             t_an_event_entry_past_the_payload_cap_still_does_not_read_back})
