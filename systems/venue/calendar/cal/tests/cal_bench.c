#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"

enum {
    AREA_BYTES = 65536,
    STEP_BYTES = 16384,
    JOURNAL_BYTES = 4194304,
    TAIL_BYTES = 128,
    MICROSECONDS = 1000000,
    EVENT_MARK = 0xC0,
    SERIES_MARK = 0x5E
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static venue_calendar_state calendar_state;
static venue_calendar_state image;
static evtest_kit kit;
static bool refusing;
static int64_t step_time_us = (int64_t)BENCH_NOW * MICROSECONDS;

static void refuser_on_event_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, CALENDAR_PUT_EVENT, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = refuser_on_event_set},
};

static const ev_module refuser_module = {.name = "calendar.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance instances[] = {
    {.module = &cal_module},
    {.module = &refuser_module},
};

static const ev_instance shared[] = {
    {.module = &venue_calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
};

static const ev_subsystem subsystem = {.name = "calendar", .catalog = &calendar_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {CALENDAR_PUT_EVENT, &calendar_put_event_entry},
    {CALENDAR_PUT_NAME, &calendar_put_name_entry},
    {CALENDAR_PUT_SLUG, &calendar_put_slug_entry},
    {CALENDAR_PUT_BRAND, &calendar_put_brand_entry},
    {CALENDAR_DROP_EVENT, &calendar_drop_event_entry},
    {CALENDAR_PUT_EVENT_SERIES, &calendar_put_event_series_entry},
    {CALENDAR_PUT_SERIES, &calendar_put_series_entry},
    {CALENDAR_DROP_SERIES, &calendar_drop_series_entry},
    {CALENDAR_DROP_EVENT_GAP, &calendar_drop_event_gap_entry},
    {CALENDAR_DROP_SERIES_GAP, &calendar_drop_series_gap_entry},
};

bool cal_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "calendar.cal", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    step_time_us = (int64_t)BENCH_NOW * MICROSECONDS;
    memset(&image, 0, sizeof image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *cal_bench_kit(void) {
    return &kit;
}

const venue_calendar_calendar *bench_calendar(void) {
    return &calendar_state.calendar;
}

void cal_bench_refusing(bool value) {
    refusing = value;
}

void cal_bench_set_time(int64_t time_us) {
    step_time_us = time_us;
}

int64_t cal_bench_seconds(int64_t seconds) {
    return seconds * MICROSECONDS;
}

int64_t cal_bench_step_time(void) {
    return step_time_us;
}

void cal_bench_id(uint8_t identity[16], uint32_t number) {
    memset(identity, 0, 16);
    identity[0] = EVENT_MARK;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void bench_series_id(uint8_t identity[16], unsigned number) {
    memset(identity, 0, 16);
    if (number == 0) return;
    identity[0] = SERIES_MARK;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

uint32_t cal_bench_number_of(const unsigned char *identity) {
    return ((unsigned)identity[14] << 8) | identity[15];
}

calendar_put_event bench_core(unsigned number, int64_t start, int64_t end, uint8_t brand) {
    calendar_put_event core = {.start_utc = start, .end_utc = end, .brand = brand, .status = 1, .kind = 1};
    cal_bench_id(core.event_id, number);
    return core;
}

const venue_calendar_entry *bench_entry(unsigned number) {
    uint8_t identity[16];
    cal_bench_id(identity, number);
    return venue_calendar_event(&calendar_state.calendar, identity);
}

bool cal_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = step_time_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

static bool fold_with_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    unsigned char buffer[TAIL_BYTES] = {0};
    uint32_t tail_bytes = (uint32_t)strlen(tail);
    memcpy(buffer, fixed, fixed_bytes);
    memcpy(buffer + fixed_bytes, tail, tail_bytes);
    return cal_bench_fold_stored(kind, buffer, fixed_bytes + tail_bytes);
}

bool bench_seed_brand(uint8_t brand) {
    static const char name[] = "Invented Brand";
    static const char url[] = "https://events.example/e/";
    calendar_brand_set head = {.brand = brand, .name_bytes = sizeof name - 1u, .url_bytes = sizeof url - 1u};
    char tail[TAIL_BYTES];
    memcpy(tail, name, sizeof name - 1u);
    memcpy(tail + sizeof name - 1u, url, sizeof url);
    return fold_with_tail(CALENDAR_BRAND_SET, &head, sizeof head, tail);
}

bool bench_seed_event(const calendar_put_event *core) {
    calendar_event_set fact;
    memcpy(&fact, core, sizeof fact);
    return cal_bench_fold_stored(CALENDAR_EVENT_SET, &fact, sizeof fact);
}

bool bench_seed_text(uint16_t kind, unsigned number, const char *text) {
    calendar_put_name head = {.text_bytes = (uint16_t)strlen(text)};
    cal_bench_id(head.event_id, number);
    return fold_with_tail(kind, &head, sizeof head, text);
}

bool bench_seed_series(unsigned number, const char *name) {
    calendar_put_series head = {.name_bytes = (uint16_t)strlen(name)};
    bench_series_id(head.series_id, number);
    return fold_with_tail(CALENDAR_SERIES_SET, &head, sizeof head, name);
}

bool bench_seed_event_series(unsigned event, unsigned series) {
    calendar_put_event_series link;
    cal_bench_id(link.event_id, event);
    bench_series_id(link.series_id, series);
    return cal_bench_fold_stored(CALENDAR_EVENT_SERIES_SET, &link, sizeof link);
}

bool cal_bench_preset(const venue_calendar_calendar *calendar) {
    return evtest_kit_preset(&kit, "venue.calendar", calendar, sizeof *calendar) == EVTEST_OK;
}

bool cal_bench_fill_events(uint32_t count) {
    venue_calendar_calendar *place = &image.calendar;
    memcpy(place, &calendar_state.calendar, sizeof *place);
    for (unsigned number = 0; number < count && number < VENUE_CALENDAR_EVENTS_CAP; number++) {
        calendar_put_event core = bench_core(number, (int64_t)number, (int64_t)number + 10, 1);
        memcpy(&place->events[number].core, &core, sizeof place->events[number].core);
        place->events[number].used = 1;
    }
    place->n_events = count;
    return cal_bench_preset(place);
}

bool bench_fill_series(unsigned count) {
    venue_calendar_calendar *place = &image.calendar;
    memcpy(place, &calendar_state.calendar, sizeof *place);
    for (unsigned number = 1; number <= count && number <= VENUE_CALENDAR_SERIES_CAP; number++) {
        bench_series_id(place->series[number - 1u].series_id, number);
        memcpy(place->series[number - 1u].name, "Filler Series", 13);
    }
    place->n_series = count;
    return cal_bench_preset(place);
}
