#include "systems/venue/staff/view_report/tests/view_report_bench.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/shifts/shifts.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"

enum {
    AREA_BYTES = 262144,
    JOURNAL_BYTES = 33554432,
    SYSTEM_NUMBER = 1,
    STAFF_SLOT = 4,
    EVENT_MARK = 0xE7,
    BRAND = 1,
    SECONDS = 1000000,
    PLANNED_ROWS_MAX = 8
};

static shifts_calendar_foreign calendar_foreign;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char scratch[sizeof(view_report_scratch)];
static shifts_state shifts_instance_state;
static contracts_state contracts_instance_state;
static venue_calendar_state calendar_shared;
static venue_people_state people_shared;
static venue_money_state money_shared;
static venue_calendar_state calendar_image;
static venue_people_state people_image;
static venue_money_state money_image;
static evtest_kit kit;
static int64_t current_now;

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_selector money_selectors[] = {
    {.name = "venue.money", .offset = 0, .bytes = sizeof(venue_money_money)},
};

static const ev_module calendar_stand_in = {.name = "venue.calendar", .selectors = calendar_selectors,
                                            .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(venue_people_state)};

static const ev_module money_stand_in = {.name = "venue.money", .selectors = money_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(venue_money_state)};

static const ev_instance shared[] = {
    {.module = &calendar_stand_in, .state = &calendar_shared, .state_bytes = sizeof calendar_shared},
    {.module = &people_stand_in, .state = &people_shared, .state_bytes = sizeof people_shared},
    {.module = &money_stand_in, .state = &money_shared, .state_bytes = sizeof money_shared},
};

static const ev_instance instances[] = {
    {.module = &shifts_module, .state = &shifts_instance_state, .state_bytes = sizeof shifts_instance_state},
    {.module = &contracts_module, .state = &contracts_instance_state, .state_bytes = sizeof contracts_instance_state},
    {.module = &view_report_module},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 3};

static void clear_images(void) {
    memset(&calendar_image, 0, sizeof calendar_image);
    memset(&people_image, 0, sizeof people_image);
    memset(&money_image, 0, sizeof money_image);
}

static bool open_kit(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 3,
                            .module = "staff.view_report", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    clear_images();
    if (!shifts_calendar_foreign_open(&calendar_foreign, NULL)) return false;
    config.foreign = &calendar_foreign.catalog;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool vr_fresh(void) {
    static bool opened;
    current_now = 0;
    if (!opened) {
        opened = open_kit();
        return opened;
    }
    kit.journal_used = 0;
    clear_images();
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *vr_kit(void) {
    return &kit;
}

const evtest *vr_get(void) {
    return &kit.bench;
}

contracts_book *vr_book(void) {
    return &contracts_instance_state.book;
}

shifts_roster *vr_roster(void) {
    return &shifts_instance_state.roster;
}

venue_people_people *vr_people(void) {
    return &people_image.people;
}

venue_calendar_calendar *vr_calendar(void) {
    return &calendar_image.calendar;
}

venue_money_money *vr_money(void) {
    return &money_image.money;
}

contracts_world vr_world(void) {
    static shifts_reader reader;
    contracts_world world;
    reader.roster = &shifts_instance_state.roster;
    reader.calendar = &calendar_image.calendar;
    world.book = &contracts_instance_state.book;
    world.reader = &reader;
    return world;
}

int32_t vr_day(const char *date) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(date), &day) ? day : 0;
}

int32_t vr_month(const char *text) {
    int32_t month_first = 0;
    return eutime_month_from_text(core_str_from_cstr(text), &month_first) ? month_first : 0;
}

int64_t vr_local(const char *date, int hour, int minute) {
    return eutime_local_to_utc(vr_day(date), hour * 3600 + minute * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

void vr_set_now(int64_t now_utc) {
    current_now = now_utc;
}

int64_t vr_now(void) {
    return current_now;
}

bool vr_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = current_now * SECONDS, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool vr_person(uint32_t number, const char *name) {
    venue_people_person *record = &people_image.people.person[number - 1u];
    memset(record, 0, sizeof *record);
    record->number = number;
    record->active = 1;
    memcpy(record->name, name, strlen(name));
    if (people_image.people.n_people < number) people_image.people.n_people = number;
    return true;
}

bool vr_people_up_to(uint32_t last) {
    char name[24];
    for (uint32_t number = people_image.people.n_people + 1u; number <= last; number++) {
        memset(name, 0, sizeof name);
        memcpy(name, "Filler 000", 10);
        name[7] = (char)('0' + number / 100u % 10u);
        name[8] = (char)('0' + number / 10u % 10u);
        name[9] = (char)('0' + number % 10u);
        if (!vr_person(number, name)) return false;
    }
    return true;
}

bool vr_position(uint8_t number, const char *name) {
    staff_position fact = {.position = number, .pay_cents = 5000};
    memcpy(fact.name, name, strlen(name));
    return vr_fold(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact);
}

bool vr_role(uint8_t position, uint8_t role) {
    staff_role fact = {.position = position, .role = role};
    return vr_fold(STAFF_CONTRACTS_ROLE_SET, &fact, sizeof fact);
}

staff_contract vr_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes) {
    staff_contract contract = {.kind = kind, .person = person, .start_day = vr_day(start_day), .daily_minutes = daily_minutes};
    if (kind == STAFF_KIND_PART_TIME || kind == STAFF_KIND_FULL_TIME) {
        contract.register_day = contract.start_day;
        contract.medical_day = contract.start_day;
        contract.break_minutes = 30;
    }
    return contract;
}

bool vr_put(const staff_contract *contract) {
    staff_contract fact = *contract;
    fact.contract = (uint16_t)(contracts_instance_state.book.n_contracts + 1u);
    return vr_fold(STAFF_CONTRACTS_CONTRACT_SET, &fact, sizeof fact);
}

static void event_id(uint8_t identity[STAFF_ID_BYTES], unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[1] = (uint8_t)number;
    identity[2] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static venue_calendar_entry *calendar_slot(unsigned number) {
    uint8_t identity[STAFF_ID_BYTES];
    venue_calendar_calendar *image = &calendar_image.calendar;
    event_id(identity, number);
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used != 0 && memcmp(image->events[index].core.event_id, identity, sizeof identity) == 0) {
            return &image->events[index];
        }
    }
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used == 0) return &image->events[index];
    }
    return NULL;
}

static bool place_event(unsigned number, int64_t start, int64_t end) {
    venue_calendar_entry *entry = calendar_slot(number);
    if (entry == NULL) return false;
    if (entry->used == 0) calendar_image.calendar.n_events++;
    entry->used = 1;
    entry->core.start_utc = start;
    entry->core.end_utc = end;
    entry->core.brand = BRAND;
    entry->core.status = 1;
    entry->core.kind = 1;
    event_id(entry->core.event_id, number);
    return true;
}

static uint8_t next_slot(unsigned event, uint8_t position) {
    uint8_t identity[STAFF_ID_BYTES];
    uint8_t taken = 0;
    event_id(identity, event);
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &shifts_instance_state.roster.event[index];
        if (entry->state == SHIFTS_ENTRY_FREE || memcmp(entry->identity, identity, sizeof identity) != 0) continue;
        for (uint32_t row = 0; row < entry->n_rows && row < SHIFTS_PER_EVENT; row++) {
            if (entry->row[row].position == position) taken++;
        }
    }
    return (uint8_t)(taken + 1u);
}

bool vr_publish(void) {
    if (evtest_kit_preset(&kit, "venue.calendar", &calendar_image.calendar, sizeof calendar_image.calendar) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "venue.people", &people_image.people, sizeof people_image.people) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "venue.money", &money_image.money, sizeof money_image.money) == EVTEST_OK;
}

bool vr_shift(const vr_shift_spec *spec) {
    int64_t start_utc = vr_local(spec->night, spec->hour, spec->minute);
    staff_shift_row row = {.position = spec->position, .person = spec->person, .pay_cents = SHIFTS_NO_PAY,
                           .flags = (uint8_t)(STAFF_ROW_ADDED | (spec->fixed ? STAFF_ROW_TIMES_FIXED : 0))};
    venue_calendar_entry *entry = calendar_slot(spec->event);
    if (entry == NULL) return false;
    if (entry->used == 0 && !place_event(spec->event, start_utc, start_utc + (int64_t)spec->minutes * 60)) return false;
    event_id(row.event, spec->event);
    row.slot = next_slot(spec->event, spec->position);
    return vr_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

static venue_money_night *night_slot(int32_t night) {
    venue_money_money *money = &money_image.money;
    uint32_t place = 0;
    while (place < money->n_nights && money->night[place].night < night) place++;
    if (place < money->n_nights && money->night[place].night == night) return &money->night[place];
    memmove(&money->night[place + 1], &money->night[place], (money->n_nights - place) * sizeof money->night[0]);
    memset(&money->night[place], 0, sizeof money->night[0]);
    money->night[place].night = night;
    money->n_nights++;
    return &money->night[place];
}

bool vr_figures(int32_t night, vr_cell cell, unsigned receipts, int32_t cents) {
    venue_money_hour *bucket = &night_slot(night)->hours[cell.lane][cell.hour];
    bucket->receipts = (uint16_t)(bucket->receipts + receipts);
    bucket->cents += cents;
    return true;
}

bool vr_device(uint8_t register_kind, int32_t from_day, const char *label) {
    venue_money_money *money = &money_image.money;
    venue_money_device *device = &money->device[money->n_devices];
    memset(device, 0, sizeof *device);
    device->device = (uint8_t)(money->n_devices + 1u);
    device->register_kind = register_kind;
    device->mirror = BOOKS_MIRROR_NONE;
    device->from_day = from_day;
    device->label_len = (uint8_t)strlen(label);
    memcpy(device->label, label, device->label_len);
    money->n_devices++;
    return true;
}

static unsigned char planned_bytes[sizeof(staff_planned) + PLANNED_ROWS_MAX * sizeof(staff_schedule_row)];

static uint32_t build_planned(int32_t month_day, uint32_t person, uint32_t count) {
    staff_planned planned = {.month_day = month_day, .index = 0, .row_count = (uint16_t)count};
    staff_schedule_row row = {.person = person, .position = 1};
    memset(planned_bytes, 0, sizeof planned_bytes);
    memcpy(planned_bytes, &planned, sizeof planned);
    for (uint32_t index = 0; index < count; index++) {
        row.start_utc = vr_local("2026-01-01", 12, 0) + (int64_t)index * 3600;
        row.end_utc = row.start_utc + 3600;
        row.slot = (uint8_t)(index + 1u);
        memcpy(planned_bytes + sizeof planned + index * sizeof row, &row, sizeof row);
    }
    return (uint32_t)(sizeof planned + count * sizeof row);
}

static bool fold_approval(int32_t month_day, uint32_t person, uint8_t late, const contracts_print *print) {
    staff_approval approval = {.hash = print->hash, .month_day = month_day, .person = person, .shifts = print->shifts,
                               .minutes = print->minutes, .late = late};
    if (print->shifts == 0 || print->shifts > PLANNED_ROWS_MAX) return false;
    return vr_fold(STAFF_CONTRACTS_PLANNED_SET, planned_bytes, build_planned(month_day, person, print->shifts)) &&
           vr_fold(STAFF_CONTRACTS_APPROVED, &approval, sizeof approval);
}

bool vr_approve(int32_t month_day, uint32_t person, uint8_t late) {
    contracts_world world;
    contracts_print print;
    if (!vr_publish()) return false;
    world = vr_world();
    return contracts_fingerprint(&world, month_day, &print) && fold_approval(month_day, person, late, &print);
}

bool vr_approve_stale(int32_t month_day, uint32_t person) {
    contracts_world world;
    contracts_print print;
    if (!vr_publish()) return false;
    world = vr_world();
    if (!contracts_fingerprint(&world, month_day, &print)) return false;
    print.hash ^= 1u;
    return fold_approval(month_day, person, 0, &print);
}

bool vr_scene(int64_t now_utc) {
    if (!vr_fresh()) return false;
    vr_set_now(now_utc);
    return vr_position(VR_BAR, "Bar") && vr_position(VR_DOOR, "Door") && vr_position(VR_BOOTH, "Booth");
}

bool vr_busy_world(void) {
    staff_contract contract = vr_contract(VR_BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    if (!vr_scene(vr_local("2027-03-02", 10, 0)) || !vr_person(VR_ANA, "Ana Petrova") || !vr_person(VR_BAR_A, "Bar A")) return false;
    if (!vr_put(&contract)) return false;
    for (unsigned night = 0; night < VR_BUSY_NIGHTS; night++) {
        vr_shift_spec early = {1 + 2 * night, "2026-11-01", 12 + (int)night * 24, 0, 240, VR_BAR, VR_BAR_A, true};
        vr_shift_spec late = {2 + 2 * night, "2026-11-01", 18 + (int)night * 24, 0, 240, VR_BAR, VR_BAR_A, true};
        if (!vr_shift(&early) || !vr_shift(&late)) return false;
    }
    return true;
}

size_t vr_number_after(const char *text, const char *marker) {
    const char *found = strstr(text, marker);
    size_t value = 0;
    if (found == NULL) return 0;
    for (found += strlen(marker); *found >= '0' && *found <= '9'; found++) value = value * 10u + (size_t)(*found - '0');
    return value;
}
