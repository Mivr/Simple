#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { CAP = 128, INPUTS = 8, BYTE_VALUES = 256, SHAPES = 4 };

typedef struct control_field {
    size_t offset;
    size_t size;
} control_field;

typedef struct byte_tally {
    uint32_t cases;
    uint32_t sound;
    uint32_t outside;
    uint32_t endless;
} byte_tally;

static const control_field CONTROL_FIELDS[] = {
    {offsetof(evinbox, system), sizeof(uint16_t)},   {offsetof(evinbox, cap), sizeof(uint32_t)},
    {offsetof(evinbox, first), sizeof(uint32_t)},    {offsetof(evinbox, end), sizeof(uint32_t)},
    {offsetof(evinbox, entries), sizeof(uint32_t)},  {offsetof(evinbox, max_entries), sizeof(uint32_t)},
};

static _Alignas(8) unsigned char exact_storage[CAP];
static unsigned char saved_bytes[CAP];
static evinbox inbox;
static evinbox saved_inbox;
static byte_tally tally;

static bool build_shape(unsigned char *bytes, uint32_t shape) {
    kit_shape limits = {.inbox_bytes = CAP, .inbox_inputs = INPUTS, .text_max = 64};
    const evplan *plan = evinbox_kit_plan(&limits);
    if (plan == NULL || !evinbox_init(&inbox, plan, 0, bytes)) return false;
    for (uint32_t value = 0; shape >= 1 && value < 3; value++) (void)kit_push_tick(&inbox, value);
    if (shape >= 2) evinbox_take(&inbox);
    for (uint32_t value = 0; shape >= 2 && value < 6; value++) (void)kit_push_tick(&inbox, value);
    if (shape == 3) evinbox_take(&inbox);
    return evinbox_sound(&inbox);
}

static bool payload_inside(const unsigned char *bytes, const evinbox_entry *entry) {
    uintptr_t start = (uintptr_t)bytes;
    uintptr_t payload = (uintptr_t)entry->payload;
    return payload >= start && payload <= start + CAP && entry->len <= start + CAP - payload;
}

static bool drain_stays_inside(const unsigned char *bytes) {
    for (uint32_t round = 0; round <= INPUTS; round++) {
        evinbox_entry entry;
        if (evinbox_count(&inbox) == 0 || !evinbox_sound(&inbox)) return true;
        if (!evinbox_peek(&inbox, &entry) || !payload_inside(bytes, &entry)) {
            tally.outside++;
            return true;
        }
        evinbox_take(&inbox);
        if (inbox.first > CAP || inbox.end > CAP) tally.outside++;
    }
    tally.endless++;
    return false;
}

static void one_change(unsigned char *bytes, size_t position, unsigned char value) {
    memcpy(&inbox, &saved_inbox, sizeof inbox);
    memcpy(bytes, saved_bytes, CAP);
    ((unsigned char *)&inbox)[position] = value;
    tally.cases++;
    if (!evinbox_sound(&inbox)) {
        evinbox_take(&inbox);
        return;
    }
    tally.sound++;
    (void)drain_stays_inside(bytes);
}

static void every_change(unsigned char *bytes) {
    memcpy(&saved_inbox, &inbox, sizeof inbox);
    memcpy(saved_bytes, bytes, CAP);
    for (size_t field = 0; field < sizeof CONTROL_FIELDS / sizeof CONTROL_FIELDS[0]; field++) {
        for (size_t index = 0; index < CONTROL_FIELDS[field].size; index++) {
            size_t position = CONTROL_FIELDS[field].offset + index;
            for (uint32_t value = 0; value < BYTE_VALUES; value++) one_change(bytes, position, (unsigned char)value);
        }
    }
}

static void t_a_changed_control_byte_is_unsound_or_reads_inside_the_storage(ctest_t *test) {
    memset(&tally, 0, sizeof tally);
    for (uint32_t shape = 0; shape < SHAPES; shape++) {
        CHECK(test, build_shape(exact_storage, shape));
        every_change(exact_storage);
    }
    CHECK_EQ_U64(test, tally.cases, SHAPES * 22u * BYTE_VALUES);
    CHECK_EQ_U64(test, tally.outside, 0);
    CHECK_EQ_U64(test, tally.endless, 0);
    CHECK(test, tally.sound > 0);
    CHECK(test, tally.sound < tally.cases);
}

static void t_every_single_byte_change_writes_nothing_past_the_guards(ctest_t *test) {
    kit_storage *storage;
    memset(&tally, 0, sizeof tally);
    for (uint32_t shape = 0; shape < SHAPES; shape++) {
        storage = kit_storage_open(CAP);
        CHECK(test, build_shape(storage->bytes, shape));
        every_change(storage->bytes);
        CHECK(test, evinbox_kit_guards_hold(storage, CAP));
    }
    CHECK_EQ_U64(test, tally.outside, 0);
    CHECK_EQ_U64(test, tally.endless, 0);
}

static void t_the_shapes_are_empty_queued_wrapped_and_full(ctest_t *test) {
    CHECK(test, build_shape(exact_storage, 0));
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, build_shape(exact_storage, 1));
    CHECK_EQ_U64(test, evinbox_count(&inbox), 3);
    CHECK(test, build_shape(exact_storage, 2));
    CHECK_EQ_U64(test, evinbox_count(&inbox), INPUTS);
    CHECK(test, inbox.first == 16 && inbox.end == 16);
    CHECK(test, build_shape(exact_storage, 3));
    CHECK(test, inbox.first > inbox.end);
}

CTEST_SUITE("evinbox_sound_byte",
            {"a_changed_control_byte_is_unsound_or_reads_inside_the_storage",
             t_a_changed_control_byte_is_unsound_or_reads_inside_the_storage},
            {"every_single_byte_change_writes_nothing_past_the_guards",
             t_every_single_byte_change_writes_nothing_past_the_guards},
            {"the_shapes_are_empty_queued_wrapped_and_full", t_the_shapes_are_empty_queued_wrapped_and_full})
