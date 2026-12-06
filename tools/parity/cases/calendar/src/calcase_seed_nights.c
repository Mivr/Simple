#include "tools/parity/cases/calendar/calcase_seed_facts.h"
#include "tools/parity/cases/calendar/calcase_seed_worlds.h"

enum { SHIFT_AFTER_MIDNIGHT = 14, SHIFT_LONG = 28, SHIFT_SHARED = 42, SHIFT_SERIES = 56, SHIFT_STATUS = 70, SHIFT_CONTROL = 84, SHIFT_ORDER = 98 };

static int64_t days(int64_t count) {
    return count * SEED_DAY;
}

static void cell_two_events(void) {
    seed_event first = {1, SEED_DEC_04_2200, SEED_DEC_05_0600, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event second = {2, SEED_DEC_05_2300, SEED_DEC_06_0700, 1, 0, SEED_STATUS_CANCELLED, 1, 0};
    seed_event_put(&first, "Example Night", NULL);
    seed_in_series(1, 1);
    seed_event_put(&second, "Second Example", NULL);
}

static void cell_after_midnight(void) {
    int64_t shift = days(SHIFT_AFTER_MIDNIGHT);
    seed_event_published(3, SEED_DEC_04_2200 + shift, SEED_DEC_05_0600 + shift, "Evening Example");
    seed_event_published(4, SEED_DEC_05_0100 + shift, SEED_DEC_05_0100 + shift + 2 * SEED_HOUR, "Late Example");
}

static void cell_long(void) {
    int64_t shift = days(SHIFT_LONG);
    seed_event_published(5, SEED_DEC_05_2300 + shift, SEED_DEC_07_0400 + shift, "Long Example");
}

static void cell_summer_time(void) {
    seed_event_published(10, SEED_MAR_28_2200, SEED_MAR_29_0600, "Spring Example");
    seed_event_published(11, SEED_OCT_24_2200, SEED_OCT_25_0600, "Autumn Example");
    seed_event_published(12, SEED_MAR_29_1200 - 2 * SEED_HOUR, SEED_MAR_29_1200, "Morning Example");
    seed_event_published(13, SEED_OCT_25_1200, SEED_OCT_25_1200 + SEED_HOUR, "Noon Example");
}

static void cell_shared(void) {
    int64_t shift = days(SHIFT_SHARED);
    seed_event first = {14, SEED_DEC_04_2200 + shift, SEED_DEC_05_0600 + shift, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event shared = {15, SEED_DEC_04_2200 + shift + SEED_HOUR, SEED_DEC_05_0600 + shift + SEED_HOUR, 2, 1, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&first, "Example Night", NULL);
    seed_in_series(14, 1);
    seed_event_put(&shared, "Shared Example", NULL);
}

static void cell_series_ids(void) {
    int64_t shift = days(SHIFT_SERIES);
    seed_event first = {16, SEED_DEC_04_2200 + shift, SEED_DEC_05_0600 + shift, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event second = {17, SEED_DEC_04_2200 + shift, SEED_DEC_05_0600 + shift, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&first, "", NULL);
    seed_in_series(16, 2);
    seed_event_put(&second, "", NULL);
    seed_in_series(17, 7);
}

static void cell_statuses(void) {
    static const uint8_t statuses[] = {0, 1, 2, 3, 4};
    int64_t shift = days(SHIFT_STATUS);
    for (uint32_t index = 0; index < sizeof statuses; index++) {
        seed_event event = {20 + index, SEED_DEC_04_2200 + shift + (int64_t)index * 60, SEED_DEC_05_0600 + shift, 1, 0, statuses[index], 1, 0};
        seed_event_put(&event, NULL, NULL);
    }
}

static void cell_control_bytes(void) {
    static const char name[] = "Tab\tNight\x01X\x7F\xC3\xA9";
    int64_t shift = days(SHIFT_CONTROL);
    seed_event event = {30, SEED_DEC_04_2200 + shift, SEED_DEC_05_0600 + shift, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&event, NULL, NULL);
    seed_event_bytes(30, name, sizeof name - 1u);
}

static void cell_order(void) {
    int64_t shift = days(SHIFT_ORDER);
    seed_event second = {43, SEED_DEC_05_2300 + shift, SEED_DEC_06_0700 + shift, 1, 0, SEED_STATUS_CANCELLED, 1, 0};
    seed_event_published(40, SEED_DEC_04_2200 + shift, SEED_DEC_05_0600 + shift, "Example Night");
    seed_in_series(40, 1);
    seed_event_published(45, SEED_DEC_04_2200 + shift, SEED_DEC_05_0600 + shift, "Tie Example");
    seed_event_published(42, SEED_DEC_04_2200 + shift - SEED_HOUR, SEED_DEC_04_2200 + shift, "Early Example");
    seed_event_put(&second, "Second Example", NULL);
}

static void catalog(void) {
    seed_begin(0xE1, 0x5E);
    seed_brand(1, "Party Hall", "https://events.example/e/");
    seed_brand(2, "Garden Stage", "");
    seed_series_put(1, "Monthly Example");
    seed_series_put(2, "");
    seed_series_put(3, "Twin");
    seed_series_put(4, "twin");
}

void seed_world_nights(void) {
    catalog();
    cell_two_events();
    cell_after_midnight();
    cell_long();
    cell_summer_time();
    cell_shared();
    cell_series_ids();
    cell_statuses();
    cell_control_bytes();
    cell_order();
}
