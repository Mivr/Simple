#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/shared/venue_money/tests/venue_money_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 12, OP_MAX = 64, PRESET_CHOICES = 6, HOURS = MONEY_FIGURE_HOURS };

typedef struct model_night {
    int32_t night;
    uint8_t source;
    uint8_t final;
    venue_money_hour hours[HOURS];
} model_night;

typedef struct model {
    model_night night[VENUE_MONEY_NIGHTS_CAP];
    books_fiscal_device_set device[VENUE_MONEY_DEVICES_CAP];
    uint32_t n_nights;
    uint32_t n_devices;
    uint32_t n_rejected;
} model;

typedef struct figures_op {
    int32_t night;
    uint16_t hours;
    uint8_t source;
    uint8_t final;
    uint16_t seed;
    uint8_t style;
} figures_op;

static model expected;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static int32_t pick_night(uint8_t mode, uint32_t raw) {
    static const int32_t edges[] = {VENUE_MONEY_NIGHT_MIN - 1, VENUE_MONEY_NIGHT_MIN, VENUE_MONEY_NIGHT_MAX,
                                    VENUE_MONEY_NIGHT_MAX + 1, INT32_MIN, INT32_MAX, 0, -1};
    if (mode % 5u == 1u) return edges[raw % 8u];
    if (mode % 5u == 2u) return (int32_t)raw;
    if (mode % 5u == 3u) return VENUE_MONEY_NIGHT_MIN + (int32_t)(raw % (VENUE_MONEY_NIGHT_MAX - VENUE_MONEY_NIGHT_MIN + 1u));
    return 20000 + (int32_t)(raw % 4u);
}

static venue_money_hour hour_of(const figures_op *given, uint32_t index) {
    static const int32_t cents[] = {INT32_MIN, INT32_MAX, 0, -1};
    venue_money_hour hour = venue_money_bench_hour(given->seed, index);
    if (given->style % 3u == 1u) hour = (venue_money_hour){.receipts = UINT16_MAX, .reserved = 0, .cents = cents[(given->seed + index) % 4u]};
    return hour;
}

static evtest_rc deliver_figures(const figures_op *given) {
    static venue_money_hour hours[HOURS + 1];
    money_sales_night_figures fixed = {.night = given->night, .source = given->source, .final = given->final, .hours = given->hours};
    for (uint32_t index = 0; index < HOURS + 1u; index++) hours[index] = hour_of(given, index);
    return venue_money_bench_figures_raw(&fixed, hours, given->hours * (uint32_t)sizeof hours[0], true);
}

static void count_unapplied(void) {
    if (expected.n_rejected < UINT32_MAX) expected.n_rejected++;
}

static uint32_t model_used(void) {
    return expected.n_nights < VENUE_MONEY_NIGHTS_CAP ? expected.n_nights : VENUE_MONEY_NIGHTS_CAP;
}

static uint32_t model_lower(int32_t night) {
    uint32_t position = 0;
    while (position < model_used() && expected.night[position].night < night) position++;
    return position;
}

static model_night *model_slot(int32_t night) {
    uint32_t used = model_used();
    uint32_t position = model_lower(night);
    if (position < used && expected.night[position].night == night) return &expected.night[position];
    if (used >= VENUE_MONEY_NIGHTS_CAP) return NULL;
    for (uint32_t index = used; index > position; index--) expected.night[index] = expected.night[index - 1u];
    expected.n_nights = used + 1u;
    return &expected.night[position];
}

static void model_figures(const figures_op *given) {
    model_night *slot;
    bool fits = given->night >= VENUE_MONEY_NIGHT_MIN && given->night <= VENUE_MONEY_NIGHT_MAX && given->hours == HOURS;
    slot = fits ? model_slot(given->night) : NULL;
    if (slot == NULL) {
        count_unapplied();
        return;
    }
    memset(slot, 0, sizeof *slot);
    slot->night = given->night;
    slot->source = given->source;
    slot->final = given->final;
    for (uint32_t index = 0; index < HOURS; index++) slot->hours[index] = hour_of(given, index);
}

static figures_op figures_of(const uint8_t *record) {
    figures_op given = {.night = pick_night(record[1], read_u32(record + 2)), .source = record[6], .final = record[7],
                     .seed = (uint16_t)(record[8] * 257u), .style = record[9]};
    given.hours = record[10] % 6u == 4u ? HOURS - 1u : record[10] % 6u == 5u ? HOURS + 1u : HOURS;
    return given;
}

static books_fiscal_device_set device_of(const uint8_t *record) {
    static const uint8_t numbers[] = {0, 1, 2, 3, 8, 9, 255, 4};
    books_fiscal_device_set device = {.device = numbers[record[1] % 8u], .register_kind = record[2], .pos_register = record[3],
                                      .from_day = (int32_t)(record[4] * 100u), .to_day = (int32_t)(record[5] * 50u),
                                      .serial_len = (uint8_t)(record[6] % 4u == 0u ? record[6] : record[6] % 17u),
                                      .memory_len = (uint8_t)(record[7] % 4u == 0u ? record[7] : record[7] % 17u),
                                      .label_len = (uint8_t)(record[8] % 4u == 0u ? record[8] : record[8] % 17u),
                                      .vendor = record[9], .mirror = record[10]};
    memset(device.serial, record[6], sizeof device.serial);
    memset(device.memory, record[7], sizeof device.memory);
    memset(device.label, record[8], sizeof device.label);
    return device;
}

static void model_device(const books_fiscal_device_set *device) {
    uint32_t used = expected.n_devices < VENUE_MONEY_DEVICES_CAP ? expected.n_devices : VENUE_MONEY_DEVICES_CAP;
    bool fits = device->device >= 1 && device->device <= VENUE_MONEY_DEVICES_CAP && device->device <= used + 1u;
    fits = fits && device->serial_len <= 16 && device->memory_len <= 16 && device->label_len <= 16;
    if (!fits) {
        count_unapplied();
        return;
    }
    expected.device[device->device - 1u] = *device;
    if (device->device > used) expected.n_devices = device->device;
}

static void apply(const uint8_t *record) {
    figures_op given = figures_of(record);
    books_fiscal_device_set device = device_of(record);
    evtest_rc result;
    if (record[0] % 2u == 0u) {
        result = deliver_figures(&given);
        require(result == EVTEST_OK || result == EVTEST_INVALID);
        if (result == EVTEST_OK) model_figures(&given);
        return;
    }
    result = venue_money_bench_device_raw(&device, true);
    require(result == EVTEST_OK);
    model_device(&device);
}

static void check_night(const venue_money_night *actual, const model_night *wanted) {
    require(actual->night == wanted->night && actual->source == wanted->source && actual->final == wanted->final);
    require(actual->reserved[0] == 0 && actual->reserved[1] == 0);
    for (uint32_t lane = 0; lane < VENUE_MONEY_LANES; lane++) {
        require(memcmp(actual->hours[lane], &wanted->hours[lane * VENUE_MONEY_LANE_HOURS], sizeof actual->hours[lane]) == 0);
    }
}

static void check_state(void) {
    const venue_money_money *state = venue_money_bench_money();
    require(state->n_nights == expected.n_nights && state->n_devices == expected.n_devices);
    require(state->n_rejected == expected.n_rejected);
    for (uint32_t index = 0; index < VENUE_MONEY_NIGHTS_CAP; index++) check_night(&state->night[index], &expected.night[index]);
    require(memcmp(state->device, expected.device, sizeof expected.device) == 0);
    for (uint32_t index = 0; index < model_used(); index++) {
        const model_night *wanted = &expected.night[index];
        const venue_money_night *found = venue_money_night_of(state, wanted->night);
        require(found != NULL && found->night == wanted->night);
        require(venue_money_night_final(state, wanted->night) == (found->final != 0));
    }
}

static bool preset_counts(uint8_t selector, uint32_t raw) {
    static const uint32_t counts[] = {0, 1023, 1024, 1025, UINT32_MAX};
    static const uint32_t devices[] = {0, 3, 7, 8, 9, UINT32_MAX};
    static venue_money_money preset;
    uint8_t choice = selector % PRESET_CHOICES;
    if (choice == 5) return false;
    memset(&preset, 0, sizeof preset);
    expected.n_nights = counts[choice];
    expected.n_devices = devices[raw % 6u];
    expected.n_rejected = raw % 2u == 0u ? UINT32_MAX - raw % 3u : 0;
    preset.n_nights = expected.n_nights;
    preset.n_devices = expected.n_devices;
    preset.n_rejected = expected.n_rejected;
    require(evtest_kit_preset(venue_money_bench_kit(), "venue.money", &preset, sizeof preset) == EVTEST_OK);
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static venue_money_money before;
    bool preset;
    size_t count = size < OP_BYTES ? 0 : (size - OP_BYTES) / OP_BYTES;
    memset(&expected, 0, sizeof expected);
    require(venue_money_bench_open());
    preset = size >= OP_BYTES && preset_counts(data[0], read_u32(data + 2));
    if (count > OP_MAX) count = OP_MAX;
    for (size_t index = 0; index < count; index++) apply(data + OP_BYTES + index * OP_BYTES);
    check_state();
    before = *venue_money_bench_money();
    require(preset || evtest_kit_refold(venue_money_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, venue_money_bench_money(), sizeof before) == 0);
    return 0;
}
