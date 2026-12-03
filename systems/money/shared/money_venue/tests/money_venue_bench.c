#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

enum {
    BENCH_AREA_BYTES = 65536,
    BENCH_JOURNAL_BYTES = 1048576,
    BENCH_PAYLOAD_BYTES = 512,
    EVENT_MARK = 0xE7,
    SERIES_MARK = 0x5E
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_payload[BENCH_PAYLOAD_BYTES];
static money_venue_state bench_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, MONEY_SALES_PUT_TAKEN_UP_TO, sizeof(uint64_t));
}

static const ev_handler refuser_handlers[] = {
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name), .entry = &calendar_event_slugged_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series), .entry = &calendar_event_series_set_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, .least = sizeof(staff_position), .entry = &staff_shifts_position_set_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, .least = sizeof(staff_defaults), .entry = &staff_shifts_defaults_set_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row), .entry = &staff_shifts_row_set_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, .least = sizeof(staff_row_drop), .entry = &staff_shifts_row_dropped_entry,
     .handle = refuser_on_fact},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen), .entry = &staff_shifts_event_frozen_entry,
     .handle = refuser_on_fact},
};

static const ev_kind_ref bench_inputs[] = {
    {MONEY_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &calendar_event_series_set_entry},
    {MONEY_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {MONEY_FOREIGN_PEOPLE_NAMED, &people_named_entry},
    {MONEY_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {MONEY_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &staff_shifts_position_set_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, &staff_shifts_defaults_set_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &staff_shifts_row_set_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &staff_shifts_row_dropped_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &staff_shifts_event_frozen_entry},
};

static const ev_module refuser_module = {.name = "money.refuser", .handlers = refuser_handlers,
                                         .handler_count = BENCH_FACT_COUNT};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &money_venue_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "money", .catalog = &money_catalog,
                                             .instances = bench_instances, .instance_count = 1};

bool money_venue_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .foreign = &money_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "money.refuser",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool money_venue_bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = money_venue_bench_open();
        return opened;
    }
    refusing = false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *money_venue_bench_kit(void) {
    return &kit;
}

const money_venue_venue *money_venue_bench_state(void) {
    return evtest_state(&kit.bench, "money.venue", NULL);
}

const money_venue_people *money_venue_bench_people(void) {
    return &money_venue_bench_state()->people;
}

evtest_rc money_venue_bench_preset_people(const money_venue_people *people) {
    static money_venue_venue image;
    image = *money_venue_bench_state();
    image.people = *people;
    return evtest_kit_preset(&kit, "money.venue", &image, sizeof image);
}

evtest_rc money_venue_bench_preset_state(const money_venue_venue *image) {
    return evtest_kit_preset(&kit, "money.venue", image, sizeof *image);
}

money_venue_venue *money_venue_bench_state_to_change(void) {
    return &bench_state.venue;
}

void money_venue_bench_refusing(bool value) {
    refusing = value;
}

evtest_rc money_venue_bench_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc money_venue_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_NOW * 1000000, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

void money_venue_bench_fold_direct_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    const ev_selector *selector = &money_venue_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&bench_state.venue, &head, bytes);
    }
}

void money_venue_bench_fold_direct(uint16_t kind, const void *bytes, uint32_t length) {
    money_venue_bench_fold_direct_at(kind, bytes, length, BENCH_NOW * 1000000);
}

evtest_rc money_venue_bench_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_NOW * 1000000, .stored = true};
    return evtest_kit_step(&kit, &event);
}

static bool fold(uint16_t kind, const void *bytes, uint32_t length) {
    return money_venue_bench_fold(kind, bytes, length, true) == EVTEST_OK;
}

static void numbered(uint8_t identity[16], uint8_t mark, unsigned number) {
    memset(identity, 0, MONEY_VENUE_ID_BYTES);
    identity[0] = mark;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void money_venue_bench_id(uint8_t identity[16], unsigned number) {
    numbered(identity, EVENT_MARK, number);
}

void money_venue_bench_series_id(uint8_t identity[16], unsigned number) {
    if (number == 0) {
        memset(identity, 0, MONEY_VENUE_ID_BYTES);
        return;
    }
    numbered(identity, SERIES_MARK, number);
}

int64_t money_venue_bench_start(unsigned night) {
    return BENCH_NOW + (int64_t)night * BENCH_DAY;
}

bool money_venue_bench_is(core_str_t value, const char *expected) {
    return value.len == strlen(expected) && (value.len == 0 || memcmp(value.ptr, expected, value.len) == 0);
}

bool money_venue_bench_event_set(const calendar_event_set *core) {
    return fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, core, sizeof *core);
}

calendar_event_set money_venue_bench_core(unsigned number, int64_t start, int64_t end, uint8_t brand) {
    calendar_event_set core = {.start_utc = start, .end_utc = end, .brand = brand, .status = 1, .kind = 1};
    money_venue_bench_id(core.event_id, number);
    return core;
}

unsigned money_venue_bench_number_of(const money_venue_event *entry) {
    return ((unsigned)entry->core.event_id[14] << 8) | entry->core.event_id[15];
}

bool money_venue_bench_event(unsigned number, int64_t start, int64_t end) {
    calendar_event_set core = money_venue_bench_core(number, start, end, 1);
    return money_venue_bench_event_set(&core);
}

bool money_venue_bench_draft(unsigned number) {
    calendar_event_set core = money_venue_bench_core(number, 0, 0, 0);
    return money_venue_bench_event_set(&core);
}

bool money_venue_bench_text_of(uint16_t kind, unsigned number, const char *text, uint32_t bytes) {
    calendar_put_name head = {.text_bytes = (uint16_t)bytes};
    money_venue_bench_id(head.event_id, number);
    memset(bench_payload, 0, sizeof bench_payload);
    memcpy(bench_payload, &head, sizeof head);
    memcpy(bench_payload + sizeof head, text, bytes);
    return fold(kind, bench_payload, (uint32_t)sizeof head + bytes);
}

bool money_venue_bench_text(uint16_t kind, unsigned number, const char *text) {
    return money_venue_bench_text_of(kind, number, text, (uint32_t)strlen(text));
}

bool money_venue_bench_remove_event(unsigned number) {
    calendar_drop_event gone;
    money_venue_bench_id(gone.event_id, number);
    return fold(MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &gone, sizeof gone);
}

bool money_venue_bench_link(unsigned event, unsigned series) {
    calendar_put_event_series link;
    money_venue_bench_id(link.event_id, event);
    money_venue_bench_series_id(link.series_id, series);
    return fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link);
}

bool money_venue_bench_fill_events(unsigned count) {
    for (unsigned number = 0; number < count; number++) {
        if (!money_venue_bench_event(number, (int64_t)number, (int64_t)number + 10)) return false;
    }
    return true;
}

const money_venue_event *money_venue_bench_entry(unsigned number) {
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    money_venue_bench_id(identity, number);
    return money_venue_event_of(money_venue_bench_state(), identity);
}

static uint32_t pack_added(const people_added *fixed, const char *name, const char *email) {
    memset(bench_payload, 0, sizeof bench_payload);
    memcpy(bench_payload, fixed, sizeof *fixed);
    memcpy(bench_payload + sizeof *fixed, name, strlen(name));
    memcpy(bench_payload + sizeof *fixed + strlen(name), email, strlen(email));
    return (uint32_t)(sizeof *fixed + strlen(name) + strlen(email));
}

evtest_rc money_venue_bench_people_fixed(const people_added *fixed, const char *name, const char *email, bool stored) {
    uint32_t length = pack_added(fixed, name, email);
    return money_venue_bench_fold(MONEY_FOREIGN_PEOPLE_ADDED, bench_payload, length, stored);
}

evtest_rc money_venue_bench_people_texts(uint32_t person, const char *name, const char *email, bool stored) {
    people_added added = {.person = person, .name_bytes = (uint16_t)strlen(name), .email_bytes = (uint16_t)strlen(email)};
    return money_venue_bench_people_fixed(&added, name, email, stored);
}

evtest_rc money_venue_bench_added_step(uint32_t person, const char *name, const char *email) {
    people_added added = {.person = person, .name_bytes = (uint16_t)strlen(name), .email_bytes = (uint16_t)strlen(email)};
    uint32_t length = pack_added(&added, name, email);
    return money_venue_bench_step(MONEY_FOREIGN_PEOPLE_ADDED, bench_payload, length);
}

evtest_rc money_venue_bench_added(uint32_t person, const char *name, const char *email) {
    return money_venue_bench_people_texts(person, name, email, true);
}

evtest_rc money_venue_bench_named(uint32_t person, const char *name) {
    people_named named = {.person = person, .name_bytes = (uint16_t)strlen(name)};
    memset(bench_payload, 0, sizeof bench_payload);
    memcpy(bench_payload, &named, sizeof named);
    memcpy(bench_payload + sizeof named, name, named.name_bytes);
    return money_venue_bench_fold(MONEY_FOREIGN_PEOPLE_NAMED, bench_payload, (uint32_t)sizeof named + named.name_bytes, true);
}

evtest_rc money_venue_bench_email_set(uint32_t person, const char *email) {
    people_email_set event = {.person = person, .email_bytes = (uint16_t)strlen(email)};
    memset(bench_payload, 0, sizeof bench_payload);
    memcpy(bench_payload, &event, sizeof event);
    memcpy(bench_payload + sizeof event, email, event.email_bytes);
    return money_venue_bench_fold(MONEY_FOREIGN_PEOPLE_EMAIL_SET, bench_payload,
                                  (uint32_t)sizeof event + event.email_bytes, true);
}

evtest_rc money_venue_bench_removed(uint32_t person) {
    people_removed removed = {.person = person};
    return money_venue_bench_fold(MONEY_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed, true);
}

evtest_rc money_venue_bench_fill_people(uint32_t count) {
    char email[] = "staff000@example.com";
    for (uint32_t person = 1; person <= count; person++) {
        evtest_rc result;
        email[5] = (char)('0' + person / 100u);
        email[6] = (char)('0' + person / 10u % 10u);
        email[7] = (char)('0' + person % 10u);
        result = money_venue_bench_added(person, "", email);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}

bool money_venue_bench_position(uint8_t number, const char *name, int32_t pay_cents) {
    staff_position fact = {.position = number, .pay_cents = pay_cents};
    memcpy(fact.name, name, strlen(name) < sizeof fact.name ? strlen(name) : sizeof fact.name);
    return fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact);
}

bool money_venue_bench_positions(void) {
    return money_venue_bench_position(BENCH_BARMAN, "barman", 7000) &&
           money_venue_bench_position(BENCH_HOST, "host", 6500) && money_venue_bench_position(BENCH_DOOR, "door", 6000);
}

bool money_venue_bench_defaults_at(unsigned series, const money_venue_line *lines, unsigned count, int64_t since_s) {
    staff_defaults fact = {.line_count = (uint16_t)count};
    uint32_t tail_bytes = (uint32_t)(count * sizeof lines[0]);
    memset(bench_payload, 0, sizeof bench_payload);
    money_venue_bench_series_id(fact.series, series);
    memcpy(bench_payload, &fact, sizeof fact);
    if (tail_bytes > 0) memcpy(bench_payload + sizeof fact, lines, tail_bytes);
    return money_venue_bench_fold_at(MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, bench_payload,
                                     (uint32_t)sizeof fact + tail_bytes, since_s * 1000000) == EVTEST_OK;
}

bool money_venue_bench_defaults(unsigned series, const money_venue_line *lines, unsigned count) {
    return money_venue_bench_defaults_at(series, lines, count, BENCH_NOW);
}

staff_shift_row money_venue_bench_row_fact(unsigned event, money_venue_bench_place place, uint8_t flags, uint32_t person) {
    staff_shift_row row = {.position = place.position, .slot = place.slot, .flags = flags, .person = person,
                           .pay_cents = MONEY_VENUE_NO_PAY};
    money_venue_bench_id(row.event, event);
    return row;
}

bool money_venue_bench_row_fact_fold(const staff_shift_row *row) {
    return fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, row, sizeof *row);
}

bool money_venue_bench_row(unsigned event, money_venue_bench_place place, uint8_t flags, uint32_t person) {
    staff_shift_row row = money_venue_bench_row_fact(event, place, flags, person);
    return money_venue_bench_row_fact_fold(&row);
}

bool money_venue_bench_drop_row(unsigned event, money_venue_bench_place place) {
    staff_row_drop drop = {.position = place.position, .slot = place.slot};
    money_venue_bench_id(drop.event, event);
    return fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop);
}

bool money_venue_bench_frozen(unsigned event, unsigned series, int64_t start, int64_t end) {
    staff_frozen fact = {.start_utc = start, .end_utc = end};
    money_venue_bench_id(fact.event, event);
    money_venue_bench_series_id(fact.series, series);
    return fold(MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &fact, sizeof fact);
}

const money_venue_held *money_venue_bench_held(unsigned event) {
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    money_venue_bench_id(identity, event);
    for (unsigned index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        const money_venue_held *held = &money_venue_bench_state()->roster.event[index];
        if (held->state != MONEY_VENUE_ENTRY_FREE && memcmp(held->identity, identity, sizeof identity) == 0) return held;
    }
    return NULL;
}

bool money_venue_bench_shifts_event(unsigned event, money_venue_shifts_event *found) {
    uint8_t identity[MONEY_VENUE_ID_BYTES];
    money_venue_bench_id(identity, event);
    return money_venue_shifts_event_of(money_venue_bench_state(), identity, found);
}

size_t money_venue_bench_view(unsigned event, money_venue_shifts_shift *shifts, size_t cap) {
    money_venue_shifts_event found;
    if (!money_venue_bench_shifts_event(event, &found)) return 0;
    return money_venue_shifts_view(money_venue_bench_state(), &found, shifts, cap);
}

unsigned money_venue_bench_code(const money_venue_shifts_shift *shift) {
    return shift->position * 1000u + shift->slot * 10u + shift->source;
}

bool money_venue_bench_scene(void) {
    money_venue_line lines[2] = {{BENCH_BARMAN, 2, -60, 60}, {BENCH_HOST, 1, -30, 0}};
    if (!money_venue_bench_open() || !money_venue_bench_positions() || !money_venue_bench_defaults(3, lines, 2)) return false;
    if (!money_venue_bench_event(1, money_venue_bench_start(1), money_venue_bench_start(1) + 7 * BENCH_HOUR)) return false;
    if (!money_venue_bench_link(1, 3)) return false;
    return money_venue_bench_event(2, money_venue_bench_start(2), money_venue_bench_start(2) + 4 * BENCH_HOUR);
}
