#include <string.h>

#include "systems/money/books/view_devices/tests/view_devices_bench.h"
#include "systems/money/books/view_devices/tests/view_devices_fuzz_seed.h"

static const int64_t extremes[] = {0, 1, -1, 100, -100, 123456, -123456, INT64_MAX, INT64_MIN, INT64_MIN + 1};
static const char *const months[] = {"2026-09-01", "2026-10-01", "2026-11-01", "2026-12-01"};
static const char *const labels[] = {"bar-1", "door;1", "x", "abcdefghijklmnop"};
static const char *const starts[] = {"2025-06-01", "2026-02-01", "2026-10-01", "2026-11-01"};
static const char *const ends[] = {NULL, NULL, "2026-10-31", "2026-11-30"};

fuzz_cursor devices_fuzz_start(const uint8_t *data, size_t size) {
    fuzz_cursor source = {.data = data, .size = size, .state = 14695981039346656037u};
    for (size_t place = 0; place < size; place++) source.state = (source.state ^ data[place]) * 1099511628211u;
    return source;
}

uint8_t devices_fuzz_byte(fuzz_cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint8_t)(source->state >> 24);
}

uint32_t devices_fuzz_pick(fuzz_cursor *source, size_t count) {
    return (uint32_t)(devices_fuzz_byte(source) % count);
}

uint32_t devices_fuzz_word(fuzz_cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)devices_fuzz_byte(source) << shift;
    return value;
}

int64_t devices_fuzz_wide(fuzz_cursor *source) {
    if (devices_fuzz_byte(source) % 3u == 0) return extremes[devices_fuzz_pick(source, sizeof extremes / sizeof extremes[0])];
    return (int64_t)((uint64_t)devices_fuzz_word(source) << 32 | devices_fuzz_word(source)) % 100000000;
}

static int64_t figure(fuzz_cursor *source) {
    return devices_fuzz_pick(source, 8) == 0u ? devices_fuzz_wide(source) : (int64_t)(devices_fuzz_word(source) % 2000001u) - 1000000;
}

static void seed_devices(fuzz_cursor *source) {
    uint32_t count = devices_fuzz_pick(source, 5);
    for (uint32_t place = 0; place < count; place++) {
        uint32_t when = devices_fuzz_pick(source, 4);
        devices_device_seed seed = {.label = devices_fuzz_pick(source, 6) == 0u ? "" : labels[devices_fuzz_pick(source, 4)], .serial = "XS000000",
                                    .memory = devices_fuzz_pick(source, 5) == 0u ? "" : "50000000",
                                    .vendor = (uint8_t)(1u + devices_fuzz_pick(source, 2)), .register_kind = (uint8_t)(1u + devices_fuzz_pick(source, 3)),
                                    .mirror = devices_fuzz_pick(source, 2) == 0u ? BOOKS_MIRROR_POS : BOOKS_MIRROR_NONE,
                                    .pos_register = (uint8_t)devices_fuzz_pick(source, 4), .from = starts[when], .until = ends[devices_fuzz_pick(source, 4)]};
        char serial[9];
        memcpy(serial, "XS000000", 9);
        serial[7] = (char)('0' + place);
        seed.serial = serial;
        if (seed.until != NULL && when > 1u) seed.until = NULL;
        (void)devices_device(&seed);
    }
}

static void seed_reports(fuzz_cursor *source) {
    uint32_t count = devices_fuzz_pick(source, 14);
    uint32_t devices = devices_book()->n_devices;
    for (uint32_t place = 0; place < count && devices > 0u; place++) {
        devices_report_seed seed = {.device = (uint8_t)(1u + devices_fuzz_pick(source, devices)), .kind = (uint8_t)(1u + devices_fuzz_pick(source, 2)),
                                    .source = (uint8_t)(1u + devices_fuzz_pick(source, 2)), .month = months[devices_fuzz_pick(source, 4)],
                                    .currency = devices_fuzz_pick(source, 5) == 0u ? 975u : 978u, .flags = (uint8_t)devices_fuzz_pick(source, 2),
                                    .review = (uint8_t)(devices_fuzz_pick(source, 3) == 0u ? devices_fuzz_pick(source, 32) : 0u),
                                    .file = devices_fuzz_pick(source, 3) == 0u ? 0u : 1000u + devices_fuzz_pick(source, 500)};
        for (int index = 0; index < BOOKS_AMOUNTS; index++) seed.amounts[index] = figure(source);
        for (int index = 0; index < BOOKS_RATES; index++) seed.rates[index] = (uint16_t)(devices_fuzz_pick(source, 3) * 900u);
        if (seed.source == BOOKS_REPORT_ZSUM) {
            seed.first_z = 1u + devices_fuzz_pick(source, 100);
            seed.z_count = (uint8_t)(1u + devices_fuzz_pick(source, 30));
            seed.last_z = seed.first_z + seed.z_count - 1u;
        }
        (void)devices_report(&seed);
    }
}

static void seed_sales(fuzz_cursor *source) {
    uint32_t count = devices_fuzz_pick(source, 6);
    for (uint32_t place = 0; place < count; place++) {
        const char *night = months[2 + devices_fuzz_pick(source, 2)];
        char day[11];
        memcpy(day, night, 11);
        day[8] = (char)('0' + 1 + devices_fuzz_pick(source, 2));
        devices_sale sale = {.night = day, .register_kind = (uint8_t)(1u + devices_fuzz_pick(source, 3)),
                             .cash = (int32_t)(devices_fuzz_word(source) % 900000u), .card = (int32_t)(devices_fuzz_word(source) % 900000u),
                             .tip = (int32_t)(devices_fuzz_word(source) % 90000u)};
        devices_sale refund = {.night = day, .register_kind = (uint8_t)(1u + devices_fuzz_pick(source, 3)),
                               .cash = (int32_t)(devices_fuzz_word(source) % 5000u), .refund = true};
        (void)devices_receipt(&sale);
        if (devices_fuzz_pick(source, 6) == 0u) (void)devices_receipt(&refund);
    }
}

static void seed_marks(fuzz_cursor *source) {
    if (devices_fuzz_pick(source, 3) != 0u) return;
    (void)devices_waive(months[devices_fuzz_pick(source, 4)], (uint8_t)devices_fuzz_pick(source, 3), (uint8_t)devices_fuzz_pick(source, 3));
}

static void seed_damage(fuzz_cursor *source) {
    fiscal_book *book = devices_book();
    if (devices_fuzz_pick(source, 10) != 0u) return;
    if (book->n_devices > 0u && devices_fuzz_pick(source, 2) == 0u) {
        uint32_t place = devices_fuzz_pick(source, book->n_devices);
        book->devices[place].label_len = (uint8_t)devices_fuzz_byte(source);
        book->devices[place].serial_len = (uint8_t)devices_fuzz_byte(source);
        book->devices[place].memory_len = (uint8_t)devices_fuzz_byte(source);
        book->devices[place].vendor = devices_fuzz_byte(source);
        book->devices[place].register_kind = (uint8_t)devices_fuzz_pick(source, 6);
    }
    if (book->n_reports > 0u) book->reports[devices_fuzz_pick(source, book->n_reports)].review = devices_fuzz_byte(source);
}

void devices_fuzz_seed_world(fuzz_cursor *source) {
    seed_devices(source);
    seed_reports(source);
    seed_sales(source);
    seed_marks(source);
    seed_damage(source);
}
