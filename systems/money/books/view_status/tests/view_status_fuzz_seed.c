#include "systems/money/books/view_status/tests/view_status_fuzz_seed.h"

#include <string.h>

#include "systems/money/books/view_status/tests/view_status_bench.h"

enum { LABEL_CHOICES = 7, NOTE_CHOICES = 5, EXTREMES = 8, PERSONS = 8 };

static const char *const days[] = {"2026-09-01", "2026-10-01", "2026-10-28", "2026-11-01", "2026-11-03", "2026-11-15", "2026-11-30", "2026-12-01"};
static const char *const labels[LABEL_CHOICES] = {"", "main", "wallet-eur", "abcdefghijklmnopqrst", "a b", "x", "leva-account"};
static const char *const device_labels[LABEL_CHOICES] = {"", "bar-1", "door", "abcdefghijklmnop", "a b", "x", "till"};
static const char *const notes[NOTE_CHOICES] = {"", "Checked by hand", "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuv", "Bank late", "a"};
static const char *const names[PERSONS] = {"Example Person", "Pat", "abcdefghijklmnopqrstuvwxyz", "Sam Example", "X", "Lee", "Kim", "Robin"};
static const uint16_t currencies[] = {978, 975, 840, 826, 999, 0, 756, 203};
static const int64_t extremes[EXTREMES] = {0, 1, -1, INT64_MAX, INT64_MIN, 99, -100, 100000000};

fuzz_cursor view_status_fuzz_start(const uint8_t *data, size_t size) {
    return (fuzz_cursor){.data = data, .size = size, .index = 0, .state = 0x9e3779b97f4a7c15ull ^ size};
}

uint8_t view_status_fuzz_byte(fuzz_cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint8_t)(source->state >> 24);
}

uint32_t view_status_fuzz_pick(fuzz_cursor *source, size_t count) {
    return (uint32_t)(view_status_fuzz_byte(source) % count);
}

uint32_t view_status_fuzz_word(fuzz_cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)view_status_fuzz_byte(source) << shift;
    return value;
}

int64_t view_status_fuzz_wide(fuzz_cursor *source) {
    if (view_status_fuzz_byte(source) % 3u == 0) return extremes[view_status_fuzz_pick(source, EXTREMES)];
    return (int64_t)(((uint64_t)view_status_fuzz_word(source) << 32 | view_status_fuzz_word(source)) % 200000001u) - 100000000;
}

const char *fuzz_day_text(fuzz_cursor *source) {
    return days[view_status_fuzz_pick(source, sizeof days / sizeof days[0])];
}

static void seed_accounts(fuzz_cursor *source) {
    uint32_t count = view_status_fuzz_pick(source, 5);
    for (uint32_t place = 0; place < count; place++) {
        status_account_seed seed = {.label = labels[view_status_fuzz_pick(source, LABEL_CHOICES)], .opened = days[view_status_fuzz_pick(source, 3)],
                                    .closed = view_status_fuzz_byte(source) % 6u == 0 ? days[3 + view_status_fuzz_pick(source, 4)] : NULL,
                                    .currency = currencies[view_status_fuzz_pick(source, sizeof currencies / sizeof currencies[0])]};
        (void)status_account(&seed);
    }
}

static void seed_statements(fuzz_cursor *source) {
    uint32_t count = view_status_fuzz_pick(source, 6);
    for (uint32_t place = 0; place < count; place++) {
        status_statement_seed seed = {.account = (uint8_t)(1u + view_status_fuzz_pick(source, 4)), .from = days[1 + view_status_fuzz_pick(source, 4)],
                                      .until = days[3 + view_status_fuzz_pick(source, 5)], .opening_cents = view_status_fuzz_wide(source),
                                      .closing_cents = view_status_fuzz_wide(source), .n_lines = view_status_fuzz_pick(source, 4),
                                      .file = view_status_fuzz_pick(source, 2)};
        (void)status_statement(&seed);
    }
}

static void seed_devices(fuzz_cursor *source) {
    uint32_t count = view_status_fuzz_pick(source, 4);
    for (uint32_t place = 0; place < count; place++) {
        status_device_seed seed = {.label = device_labels[view_status_fuzz_pick(source, LABEL_CHOICES)], .from = days[view_status_fuzz_pick(source, 3)],
                                   .register_kind = (uint8_t)view_status_fuzz_pick(source, 4), .mirror = (uint8_t)view_status_fuzz_pick(source, 2)};
        (void)status_device(&seed);
    }
}

static void seed_people(fuzz_cursor *source) {
    uint32_t count = view_status_fuzz_pick(source, PERSONS + 1u);
    for (uint32_t place = 0; place < count; place++) status_person(place + 1u, names[view_status_fuzz_pick(source, PERSONS)]);
}

void fuzz_seed_world(fuzz_cursor *source) {
    seed_accounts(source);
    seed_statements(source);
    seed_devices(source);
    seed_people(source);
}

static int64_t mark_time(fuzz_cursor *source) {
    if (view_status_fuzz_byte(source) % 8u == 0) return view_status_fuzz_wide(source);
    return (int64_t)1796000000 + (int64_t)view_status_fuzz_pick(source, 900000);
}

void fuzz_seed_marks(fuzz_cursor *source) {
    uint32_t count = view_status_fuzz_byte(source) % 4u == 0 ? view_status_fuzz_pick(source, 11) : view_status_fuzz_pick(source, 4);
    for (uint32_t place = 0; place < count; place++) {
        status_mark_seed seed = {.month = days[3],
                                 .item = (uint8_t)(view_status_fuzz_byte(source) % 8u == 0 ? view_status_fuzz_pick(source, 12)
                                         : 1u + view_status_fuzz_pick(source, 9)),
                                 .action = (uint8_t)(1u + view_status_fuzz_pick(source, 3)), .subject = (uint8_t)view_status_fuzz_pick(source, 4),
                                 .report = (uint8_t)view_status_fuzz_pick(source, 4), .person = view_status_fuzz_pick(source, PERSONS + 2u),
                                 .decided_utc = mark_time(source), .note = notes[view_status_fuzz_pick(source, NOTE_CHOICES)]};
        status_mark(&seed);
    }
}

void fuzz_seed_closed(fuzz_cursor *source) {
    if (view_status_fuzz_byte(source) % 3u != 0) return;
    status_close_seed seed = {.month = days[view_status_fuzz_byte(source) % 4u == 0 ? 1 : 3], .person = view_status_fuzz_pick(source, PERSONS + 2u),
                              .closes = (uint8_t)view_status_fuzz_pick(source, 4), .reopens = (uint8_t)view_status_fuzz_pick(source, 3),
                              .closed_utc = mark_time(source),
                              .figures = {view_status_fuzz_wide(source), view_status_fuzz_wide(source), view_status_fuzz_wide(source),
                                          view_status_fuzz_wide(source),
                                          view_status_fuzz_wide(source), view_status_fuzz_wide(source), view_status_fuzz_wide(source)}};
    status_closed(&seed);
}

void fuzz_poke(fuzz_cursor *source) {
    if (view_status_fuzz_byte(source) % 16u == 0) status_book()->accounts[0].label_len = (uint8_t)view_status_fuzz_byte(source);
    if (view_status_fuzz_byte(source) % 16u == 0) status_fiscal()->devices[0].label_len = (uint8_t)view_status_fuzz_byte(source);
    if (view_status_fuzz_byte(source) % 32u == 0) status_months()->n_marks = view_status_fuzz_word(source);
    if (view_status_fuzz_byte(source) % 32u == 0) status_months()->n_months = view_status_fuzz_word(source);
    if (view_status_fuzz_byte(source) % 32u == 0) status_book()->n_accounts = view_status_fuzz_word(source);
    if (view_status_fuzz_byte(source) % 32u == 0) status_fiscal()->n_devices = view_status_fuzz_word(source);
}

static int32_t pick_day(fuzz_cursor *source) {
    if (view_status_fuzz_byte(source) % 8u == 0) return (int32_t)view_status_fuzz_word(source);
    return status_day(days[view_status_fuzz_pick(source, sizeof days / sizeof days[0])]) + (int32_t)view_status_fuzz_pick(source, 12);
}

static void list_item(fuzz_cursor *source, monthcheck_item *item) {
    item->state = view_status_fuzz_byte(source) % 16u == 0 ? view_status_fuzz_byte(source) : (uint8_t)(1u + view_status_fuzz_pick(source, 6));
    item->code = view_status_fuzz_byte(source) % 12u == 0 ? view_status_fuzz_byte(source) : (uint8_t)view_status_fuzz_pick(source, 26);
    item->subject = view_status_fuzz_byte(source) % 4u == 0 ? view_status_fuzz_word(source) : view_status_fuzz_pick(source, 6);
    item->day = pick_day(source);
    item->count = view_status_fuzz_byte(source) % 4u == 0 ? view_status_fuzz_word(source) : view_status_fuzz_pick(source, 30);
    item->amount_cents = view_status_fuzz_wide(source);
    item->target_day = pick_day(source);
}

void fuzz_list(fuzz_cursor *source, monthcheck_list *list) {
    memset(list, 0, sizeof *list);
    for (uint32_t place = 0; place < MONTHCHECK_ITEMS; place++) list_item(source, &list->items[place]);
    list->month_day = pick_day(source);
    list->close_from_day = pick_day(source);
    list->closed = (uint8_t)view_status_fuzz_pick(source, 2);
    list->ready = (uint8_t)view_status_fuzz_pick(source, 2);
    list->changed = (uint8_t)view_status_fuzz_pick(source, 2);
}
