#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

enum { UUID_TEXT_BYTES = 36, HEX_BASE = 16, MINUTE_S = 60, FOLD_BYTES = 512 };

static venue_calendar_calendar calendar_image;
static venue_people_people people_image;
static _Alignas(8) unsigned char folded[FOLD_BYTES];

static const char *const uuids[BENCH_NAMES] = {
    "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d", "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f",
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33", "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99",
    "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00", "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10"};

const char *bench_uuid_of(bench_name name) {
    return name < BENCH_NAMES ? uuids[name] : uuids[0];
}

static int hex_value(char letter) {
    if (letter >= '0' && letter <= '9') return letter - '0';
    if (letter >= 'a' && letter <= 'f') return letter - 'a' + 10;
    if (letter >= 'A' && letter <= 'F') return letter - 'A' + 10;
    return -1;
}

bool bench_uuid(const char *text, uint8_t identity[STAFF_ID_BYTES]) {
    size_t place = 0;
    if (strlen(text) != UUID_TEXT_BYTES) return false;
    for (size_t index = 0; index < STAFF_ID_BYTES; index++) {
        int high = 0;
        int low = 0;
        if (text[place] == '-') place++;
        high = hex_value(text[place]);
        low = hex_value(text[place + 1u]);
        if (high < 0 || low < 0) return false;
        identity[index] = (uint8_t)(high * HEX_BASE + low);
        place += 2u;
    }
    return true;
}

int64_t bench_local(const char *date, int32_t minute) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return eutime_local_to_utc(day, minute * MINUTE_S, VENUE_CALENDAR_UTC_OFFSET_S);
}

venue_calendar_calendar *bench_calendar_image(void) {
    return &calendar_image;
}

venue_people_people *bench_people_image(void) {
    return &people_image;
}

static venue_calendar_entry *free_entry(void) {
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (calendar_image.events[index].used == 0u) return &calendar_image.events[index];
    }
    return NULL;
}

bool ask_shifts_bench_event(const bench_event_spec *spec) {
    venue_calendar_entry *entry = free_entry();
    if (entry == NULL || !bench_uuid(spec->uuid, entry->core.event_id)) return false;
    entry->used = 1;
    entry->core.start_utc = bench_local(spec->date, spec->minute);
    entry->core.end_utc = entry->core.start_utc + (int64_t)spec->minutes_long * MINUTE_S;
    entry->core.brand = 1;
    entry->core.status = 1;
    entry->core.kind = 1;
    memcpy(entry->name, spec->name, strlen(spec->name) < sizeof entry->name ? strlen(spec->name) : sizeof entry->name);
    if (spec->series != NULL && !bench_uuid(spec->series, entry->series)) return false;
    calendar_image.n_events++;
    return true;
}

static bool bench_series(bench_name name, const char *title) {
    venue_calendar_series_entry *series = &calendar_image.series[calendar_image.n_series];
    if (calendar_image.n_series >= VENUE_CALENDAR_SERIES_CAP) return false;
    memcpy(series->name, title, strlen(title));
    calendar_image.n_series++;
    return bench_uuid(bench_uuid_of(name), series->series_id);
}

static void bench_person(uint32_t number, const char *name, const char *email, bool active) {
    venue_people_person *person = &people_image.person[number - 1u];
    person->number = number;
    person->active = active ? 1u : 0u;
    memcpy(person->name, name, strlen(name));
    memcpy(person->email, email, strlen(email));
    if (people_image.n_people < number) people_image.n_people = number;
}

bool bench_commit(void) {
    evtest_kit *opened = ask_shifts_bench_kit();
    if (evtest_kit_preset(opened, "venue.calendar", &calendar_image, sizeof calendar_image) != EVTEST_OK) return false;
    return evtest_kit_preset(opened, "venue.people", &people_image, sizeof people_image) == EVTEST_OK;
}

bool ask_shifts_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload,
                          .time_us = bench_local("2026-12-01", 720) * 1000000, .stored = true};
    return evtest_kit_fold(ask_shifts_bench_kit(), &event) == EVTEST_OK;
}

bool ask_shifts_bench_position(uint8_t number, const char *name, int32_t pay_cents) {
    staff_position fact = {.position = number, .pay_cents = pay_cents};
    memcpy(fact.name, name, strlen(name) < sizeof fact.name ? strlen(name) : sizeof fact.name);
    return ask_shifts_bench_fold(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact);
}

bool ask_shifts_bench_defaults(const char *series, const staff_default_line *lines, uint16_t count) {
    staff_defaults fact = {.line_count = count};
    uint32_t tail_bytes = (uint32_t)count * STAFF_DEFAULT_LINE_BYTES;
    if (!bench_uuid(series, fact.series) || sizeof fact + tail_bytes > sizeof folded) return false;
    memset(folded, 0, sizeof folded);
    memcpy(folded, &fact, sizeof fact);
    if (tail_bytes > 0u) memcpy(folded + sizeof fact, lines, tail_bytes);
    return ask_shifts_bench_fold(STAFF_SHIFTS_DEFAULTS_SET, folded, (uint32_t)sizeof fact + tail_bytes);
}

bool ask_shifts_bench_row(const char *event, const staff_shift_row *row) {
    staff_shift_row fact = *row;
    return bench_uuid(event, fact.event) && ask_shifts_bench_fold(STAFF_SHIFTS_ROW_SET, &fact, sizeof fact);
}

bool ask_shifts_bench_note(const char *event, uint8_t position, uint8_t slot, const char *text) {
    staff_note note = {.position = position, .slot = slot, .note_bytes = (uint16_t)strlen(text)};
    if (!bench_uuid(event, note.event) || sizeof note + note.note_bytes > sizeof folded) return false;
    memset(folded, 0, sizeof folded);
    memcpy(folded, &note, sizeof note);
    memcpy(folded + sizeof note, text, note.note_bytes);
    return ask_shifts_bench_fold(STAFF_SHIFTS_NOTE_SET, folded, (uint32_t)sizeof note + note.note_bytes);
}

static void scene_people(void) {
    bench_person(BENCH_ALEX, "Alex Example", "alex@example.com", true);
    bench_person(BENCH_SAM, "Sam Sample", "sam@example.com", true);
    bench_person(BENCH_KIM, "Kim Sample", "kim@example.com", true);
    bench_person(BENCH_JO, "Jo Placeholder", "jo@example.com", true);
    bench_person(BENCH_ROBIN, "Robin Gone", "robin@example.com", false);
}

static bool scene_positions(void) {
    return ask_shifts_bench_position(BENCH_BARMAN, "barman", 7000) && ask_shifts_bench_position(BENCH_HOST, "host", 6500) &&
           ask_shifts_bench_position(BENCH_SECURITY, "security", SHIFTS_NO_PAY) && ask_shifts_bench_position(BENCH_DOOR, "door", 6000) &&
           ask_shifts_bench_position(BENCH_DJ, "dj", 9000);
}

static bool scene_calendar(void) {
    const char *velvet = bench_uuid_of(BENCH_VELVET);
    bench_event_spec events[] = {
        {bench_uuid_of(BENCH_FRI), "2026-12-04", 1320, 420, "Velvet Friday", velvet},
        {bench_uuid_of(BENCH_LOUNGE), "2026-12-04", 1380, 240, "Late Lounge", NULL},
        {bench_uuid_of(BENCH_SUN), "2026-12-06", 1080, 240, "Quiet Sunday", NULL},
        {bench_uuid_of(BENCH_FRI2), "2026-12-11", 1320, 420, "Velvet Friday", velvet}};
    if (!bench_series(BENCH_VELVET, "Velvet Nights") || !bench_series(BENCH_QUIET, "Quiet Sundays")) return false;
    for (size_t index = 0; index < sizeof events / sizeof events[0]; index++) {
        if (!ask_shifts_bench_event(&events[index])) return false;
    }
    return true;
}

bool ask_shifts_bench_scene(void) {
    static const staff_default_line velvet[] = {
        {BENCH_BARMAN, 2, -60, 60}, {BENCH_HOST, 1, -30, 0}, {BENCH_SECURITY, 1, -15, 0}};
    if (!ask_shifts_bench_open()) return false;
    scene_people();
    if (!scene_positions() || !scene_calendar()) return false;
    return ask_shifts_bench_defaults(bench_uuid_of(BENCH_VELVET), velvet, 3) && bench_commit();
}
