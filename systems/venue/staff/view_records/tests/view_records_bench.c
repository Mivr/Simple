#include "systems/venue/staff/view_records/tests/view_records_bench.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"

enum {
    AREA_BYTES = 1048576,
    JOURNAL_BYTES = 16777216,
    BUILD_BYTES = 1024,
    SYSTEM_NUMBER = 1,
    STAFF_SLOT = 4
};

static shifts_calendar_foreign calendar_foreign;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char build[BUILD_BYTES];
static _Alignas(8) unsigned char scratch[sizeof(view_records_scratch)];
static shifts_state roster_state;
static contracts_state book_state;
static contracts_book staged_book;
static venue_calendar_state calendar_shared;
static venue_people_state people_shared;
static shifts_roster staged_roster;
static venue_calendar_calendar staged_calendar;
static venue_people_people staged_people;
static evtest_kit kit;

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module calendar_stand_in = {.name = "venue.calendar", .selectors = calendar_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(venue_calendar_state)};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &calendar_stand_in, .state = &calendar_shared, .state_bytes = sizeof calendar_shared},
    {.module = &people_stand_in, .state = &people_shared, .state_bytes = sizeof people_shared},
};

static const ev_instance instances[] = {
    {.module = &contracts_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &shifts_module, .state = &roster_state, .state_bytes = sizeof roster_state},
    {.module = &view_records_module},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 3};

bool rb_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.view_records", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    memset(&staged_roster, 0, sizeof staged_roster);
    memset(&staged_book, 0, sizeof staged_book);
    memset(&staged_calendar, 0, sizeof staged_calendar);
    memset(&staged_people, 0, sizeof staged_people);
    if (!shifts_calendar_foreign_open(&calendar_foreign, NULL)) return false;
    config.foreign = &calendar_foreign.catalog;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

unsigned char *rb_scratch(size_t *bytes) {
    *bytes = sizeof scratch;
    return scratch;
}

evtest_kit *rb_kit(void) {
    return &kit;
}

const evtest *rb_get(void) {
    return &kit.bench;
}

shifts_roster *rb_roster(void) {
    return &staged_roster;
}

contracts_book *rb_book(void) {
    return &staged_book;
}

bool rb_fresh(void) {
    static bool opened;
    if (!opened) {
        opened = rb_open();
        return opened;
    }
    kit.journal_used = 0;
    memset(&staged_roster, 0, sizeof staged_roster);
    memset(&staged_book, 0, sizeof staged_book);
    memset(&staged_calendar, 0, sizeof staged_calendar);
    memset(&staged_people, 0, sizeof staged_people);
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

venue_calendar_calendar *rb_calendar(void) {
    return &staged_calendar;
}

venue_people_people *rb_people(void) {
    return &staged_people;
}

bool rb_publish(void) {
    if (evtest_kit_preset(&kit, "staff.contracts", &staged_book, sizeof staged_book) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "staff.roster", &staged_roster, sizeof staged_roster) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "venue.calendar", &staged_calendar, sizeof staged_calendar) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "venue.people", &staged_people, sizeof staged_people) == EVTEST_OK;
}

int64_t rb_local(const char *date, int32_t hour, int32_t minute) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return eutime_local_to_utc(day, hour * 3600 + minute * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

int32_t rb_day(const char *date) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(date), &day) ? day : 0;
}

static int nibble(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    return digit - 'a' + 10;
}

void rb_id(uint8_t identity[16], const char *text) {
    size_t cursor = 0;
    for (size_t index = 0; index < 16; index++) {
        while (text[cursor] == '-') cursor++;
        identity[index] = (uint8_t)(nibble(text[cursor]) * 16 + nibble(text[cursor + 1u]));
        cursor += 2;
    }
}

void rb_person(uint32_t number, const char *name, const char *email, bool active) {
    venue_people_person *record = &staged_people.person[number - 1u];
    memset(record, 0, sizeof *record);
    record->number = number;
    record->active = active ? 1u : 0u;
    memcpy(record->name, name, strlen(name));
    memcpy(record->email, email, strlen(email));
    if (staged_people.n_people < number) staged_people.n_people = number;
}

static void fold_roster(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_selector *selector = &shifts_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&staged_roster, &head, payload);
    }
}

void rb_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    fold_roster(kind, payload, bytes, time_us);
}

bool rb_position(uint8_t number, const char *name, int32_t pay_cents) {
    staff_position fact = {.position = number, .pay_cents = pay_cents};
    memcpy(fact.name, name, strlen(name) < sizeof fact.name ? strlen(name) : sizeof fact.name);
    fold_roster(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, 0);
    return true;
}

bool rb_defaults(const char *series, const shifts_line *lines, unsigned count, int64_t since_utc) {
    staff_defaults fact = {.line_count = (uint16_t)count};
    uint32_t tail_bytes = (uint32_t)(count * sizeof lines[0]);
    memset(build, 0, sizeof build);
    rb_id(fact.series, series);
    memcpy(build, &fact, sizeof fact);
    if (tail_bytes > 0) memcpy(build + sizeof fact, lines, tail_bytes);
    fold_roster(STAFF_SHIFTS_DEFAULTS_SET, build, (uint32_t)sizeof fact + tail_bytes, since_utc * 1000000);
    return true;
}

bool rb_series(const char *series, const char *name) {
    venue_calendar_series_entry *entry = &staged_calendar.series[staged_calendar.n_series];
    if (staged_calendar.n_series >= VENUE_CALENDAR_SERIES_CAP) return false;
    rb_id(entry->series_id, series);
    memcpy(entry->name, name, strlen(name));
    staged_calendar.n_series++;
    return true;
}

static venue_calendar_entry *calendar_slot(const uint8_t identity[16]) {
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &staged_calendar.events[index];
        if (entry->used != 0 && memcmp(entry->core.event_id, identity, 16) == 0) return entry;
    }
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (staged_calendar.events[index].used == 0) return &staged_calendar.events[index];
    }
    return NULL;
}

bool rb_event(const rb_event_spec *event) {
    uint8_t identity[16];
    venue_calendar_entry *entry;
    rb_id(identity, event->event);
    entry = calendar_slot(identity);
    if (entry == NULL) return false;
    if (entry->used == 0) staged_calendar.n_events++;
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    memcpy(entry->core.event_id, identity, 16);
    entry->core.start_utc = rb_local(event->date, event->hour, event->minute);
    entry->core.end_utc = entry->core.start_utc + (int64_t)event->minutes_long * 60;
    entry->core.brand = 1;
    entry->core.status = event->status != 0 ? event->status : 1u;
    entry->core.kind = 1;
    memcpy(entry->name, event->name, strlen(event->name));
    if (event->series != NULL) rb_id(entry->series, event->series);
    return true;
}

bool rb_drop_event(const char *event) {
    uint8_t identity[16];
    venue_calendar_entry *entry;
    rb_id(identity, event);
    entry = calendar_slot(identity);
    if (entry == NULL || entry->used == 0) return false;
    memset(entry, 0, sizeof *entry);
    staged_calendar.n_events--;
    return true;
}

static staff_shift_row row_fact(const rb_row_spec *row) {
    staff_shift_row fact = {.position = row->position, .slot = row->slot, .flags = row->flags, .person = row->person,
                            .pay_cents = SHIFTS_NO_PAY};
    rb_id(fact.event, row->event);
    return fact;
}

bool rb_row(const rb_row_spec *row) {
    staff_shift_row fact = row_fact(row);
    fold_roster(STAFF_SHIFTS_ROW_SET, &fact, sizeof fact, 0);
    return true;
}

bool rb_row_timed(const rb_row_spec *row, int16_t start_offset, int16_t end_offset, int32_t pay_cents) {
    staff_shift_row fact = row_fact(row);
    fact.start_offset = start_offset;
    fact.end_offset = end_offset;
    fact.pay_cents = pay_cents;
    fold_roster(STAFF_SHIFTS_ROW_SET, &fact, sizeof fact, 0);
    return true;
}

bool rb_drop_row(const char *event, uint8_t position, uint8_t slot) {
    staff_row_drop drop = {.position = position, .slot = slot};
    rb_id(drop.event, event);
    fold_roster(STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop, 0);
    return true;
}

bool rb_note(const char *event, uint8_t position, uint8_t slot, const char *text) {
    staff_note note = {.position = position, .slot = slot, .note_bytes = (uint16_t)strlen(text)};
    rb_id(note.event, event);
    memset(build, 0, sizeof build);
    memcpy(build, &note, sizeof note);
    memcpy(build + sizeof note, text, note.note_bytes);
    fold_roster(STAFF_SHIFTS_NOTE_SET, build, (uint32_t)sizeof note + note.note_bytes, 0);
    return true;
}

bool rb_frozen(const char *event, const char *series, int64_t start_utc, int64_t end_utc) {
    staff_frozen fact = {.start_utc = start_utc, .end_utc = end_utc};
    rb_id(fact.event, event);
    if (series != NULL) rb_id(fact.series, series);
    fold_roster(STAFF_SHIFTS_EVENT_FROZEN, &fact, sizeof fact, 0);
    return true;
}

static bool scene_people(void) {
    rb_person(RB_ALEX, "Alex Example", "alex@example.com", true);
    rb_person(RB_SAM, "Sam Sample", "sam@example.com", true);
    rb_person(RB_KIM, "Kim Sample", "kim@example.com", true);
    rb_person(RB_JO, "Jo Placeholder", "jo@example.com", true);
    rb_person(RB_ROBIN, "Robin Gone", "robin@example.com", false);
    return true;
}

static bool scene_positions(void) {
    return rb_position(RB_BARMAN, "barman", 7000) && rb_position(RB_HOST, "host", 6500) &&
           rb_position(RB_SECURITY, "security", SHIFTS_NO_PAY) && rb_position(RB_DOOR, "door", 6000) &&
           rb_position(RB_DJ, "dj", 9000);
}

static bool scene_calendar(void) {
    rb_event_spec friday = {RB_FRI, "2026-12-04", 22, 0, 420, "Velvet Friday", RB_VELVET, 0};
    rb_event_spec lounge = {RB_LOUNGE, "2026-12-04", 23, 0, 240, "Late Lounge", NULL, 0};
    rb_event_spec sunday = {RB_SUN, "2026-12-06", 18, 0, 240, "Quiet Sunday", NULL, 0};
    rb_event_spec second = {RB_FRI2, "2026-12-11", 22, 0, 420, "Velvet Friday", RB_VELVET, 0};
    return rb_series(RB_VELVET, "Velvet Nights") && rb_series(RB_QUIET, "Quiet Sundays") && rb_event(&friday) &&
           rb_event(&lounge) && rb_event(&sunday) && rb_event(&second);
}

bool rb_scene(void) {
    static const shifts_line velvet[] = {{RB_BARMAN, 2, -60, 60}, {RB_HOST, 1, -30, 0}, {RB_SECURITY, 1, -15, 0}};
    if (!rb_open() || !scene_people() || !scene_positions() || !scene_calendar()) return false;
    return rb_defaults(RB_VELVET, velvet, 3, rb_local("2026-12-01", 12, 0)) && rb_publish();
}

staff_contract rb_contract_of(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes) {
    staff_contract contract = {.kind = kind, .person = person, .start_day = rb_day(start_day),
                               .daily_minutes = daily_minutes};
    if (kind == STAFF_KIND_PART_TIME || kind == STAFF_KIND_FULL_TIME) {
        contract.register_day = contract.start_day;
        contract.medical_day = contract.start_day;
        contract.break_minutes = 30;
    }
    return contract;
}

bool rb_contract(const staff_contract *contract) {
    if (staged_book.n_contracts >= CONTRACTS_CAP) return false;
    staged_book.contract[staged_book.n_contracts] = *contract;
    staged_book.contract[staged_book.n_contracts].contract = (uint16_t)(staged_book.n_contracts + 1u);
    staged_book.n_contracts++;
    return true;
}

bool rb_role(uint8_t position, uint8_t role) {
    if (position == 0 || position > CONTRACTS_ROLES_CAP) return false;
    staged_book.role[position - 1u].position = position;
    staged_book.role[position - 1u].role = role;
    return true;
}

bool rb_approval(int32_t month_day, const staff_schedule_row *rows, uint16_t count) {
    staff_approval *approval = &staged_book.approval[staged_book.n_approvals];
    if (staged_book.n_approvals >= CONTRACTS_APPROVALS_CAP || staged_book.n_rows + count > CONTRACTS_ROWS_CAP) return false;
    approval->month_day = month_day;
    approval->person = RB_ALEX;
    approval->shifts = count;
    memcpy(&staged_book.row[staged_book.n_rows], rows, (size_t)count * sizeof rows[0]);
    staged_book.n_rows += count;
    staged_book.n_approvals++;
    return true;
}

staff_schedule_row rb_schedule_row(const char *date, int32_t hour, int32_t minutes_long, uint32_t person) {
    staff_schedule_row row = {.start_utc = rb_local(date, hour, 0), .person = person, .position = RB_BARMAN, .slot = 1};
    row.end_utc = row.start_utc + (int64_t)minutes_long * 60;
    return row;
}
