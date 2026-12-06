#ifndef SYSTEMS_MONEY_SHARED_MONEY_VENUE_SRC_MONEY_VENUE_PART_H
#define SYSTEMS_MONEY_SHARED_MONEY_VENUE_SRC_MONEY_VENUE_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/shared/money_venue/money_venue.h"

enum {
    MONEY_VENUE_MICROSECONDS = 1000000,
    MONEY_VENUE_SCAN_PAGE = 48,
    MONEY_VENUE_SCAN_SHORTEST_S = 86400,
    MONEY_VENUE_CALENDAR_NOT_FOUND = MONEY_VENUE_EVENTS_CAP
};

typedef struct money_venue_shifts_item {
    uint8_t position;
    uint8_t slot;
    uint8_t source;
    uint8_t flags;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} money_venue_shifts_item;

typedef struct money_venue_shifts_scope {
    const money_venue_roster *roster;
    const money_venue_held *entry;
    const money_venue_defaults *defaults;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t state;
} money_venue_shifts_scope;

typedef struct money_venue_shifts_walk {
    money_venue_shifts_scope scope;
    uint8_t row;
    uint8_t head;
    uint8_t taken;
} money_venue_shifts_walk;

typedef struct money_venue_shifts_place {
    uint8_t position;
    uint8_t slot;
} money_venue_shifts_place;

typedef bool (*money_venue_shifts_visit_fn)(void *context, const money_venue_event *entry);

uint32_t money_venue_calendar_find_event(const money_venue_calendar *calendar, const uint8_t *identity);
bool money_venue_calendar_id_is_zero(const uint8_t *identity);
bool money_venue_calendar_has_core(const money_venue_event *entry);
void money_venue_calendar_count_unapplied(money_venue_calendar *calendar);
size_t money_venue_calendar_insert_by_start(const money_venue_event *entry, const money_venue_event **out, size_t count,
                                            size_t cap);
size_t money_venue_calendar_between(const money_venue_calendar *calendar, const money_venue_span *span,
                                    const money_venue_event **out, size_t cap);
money_venue_event *money_venue_calendar_entry_or_new(money_venue_calendar *calendar, const uint8_t *identity);
bool money_venue_calendar_text_fits(uint32_t bytes, uint32_t limit, ev_bytes tail);
void money_venue_calendar_copy_text(char *place, size_t cap, const unsigned char *text, uint32_t bytes);

bool money_venue_shifts_same_id(const uint8_t *left, const uint8_t *right);
bool money_venue_shifts_known_event(const money_venue_event *entry);
uint32_t money_venue_shifts_entry_at(const money_venue_roster *roster, const uint8_t identity[MONEY_VENUE_ID_BYTES]);
const money_venue_held *money_venue_shifts_entry_of(const money_venue_roster *roster,
                                                    const uint8_t identity[MONEY_VENUE_ID_BYTES]);
uint32_t money_venue_shifts_free_entry(const money_venue_roster *roster);
uint32_t money_venue_shifts_free_series(const money_venue_roster *roster);
uint32_t money_venue_shifts_series_at(const money_venue_roster *roster, const uint8_t series[MONEY_VENUE_ID_BYTES]);
uint32_t money_venue_shifts_row_index(const money_venue_held *entry, money_venue_shifts_place place);
int32_t money_venue_shifts_position_pay(const money_venue_roster *roster, uint8_t number);
const money_venue_defaults *money_venue_shifts_applying(const money_venue_roster *roster,
                                                        const uint8_t series[MONEY_VENUE_ID_BYTES], int64_t start_utc);
const money_venue_line *money_venue_shifts_find_head(const money_venue_defaults *defaults,
                                                     money_venue_shifts_place place);
bool money_venue_shifts_head_at(const money_venue_defaults *defaults, uint8_t head, money_venue_shifts_item *out);

bool money_venue_shifts_classify(const money_venue_shifts_scope *scope, const money_venue_row *row,
                                 money_venue_shifts_item *out);
void money_venue_shifts_walk_start(money_venue_shifts_walk *walk, const money_venue_shifts_scope *scope);
bool money_venue_shifts_walk_next(money_venue_shifts_walk *walk, money_venue_shifts_item *out);
void money_venue_shifts_scope_of(const money_venue_roster *roster, const money_venue_shifts_event *event,
                                 money_venue_shifts_scope *out);
void money_venue_shifts_shift_of(const money_venue_shifts_scope *scope, const money_venue_shifts_item *item,
                                 money_venue_shifts_shift *out);
void money_venue_shifts_scan(const money_venue_calendar *calendar, const money_venue_span *span,
                             money_venue_shifts_visit_fn visit, void *context);

int64_t money_venue_shifts_seconds_of(int64_t time_us);
int64_t money_venue_shifts_clamped_add(int64_t base, int64_t delta);
void money_venue_shifts_count_up(uint32_t *counter);
void money_venue_shifts_count_down(uint32_t *counter);
uint32_t money_venue_shifts_claim_entry(money_venue_roster *roster, const uint8_t identity[MONEY_VENUE_ID_BYTES]);
void money_venue_shifts_freeze_entry(money_venue_roster *roster, uint32_t index, const staff_frozen *frozen);

void money_venue_apply_event_set(money_venue_calendar *state, const calendar_event_set *event);
void money_venue_apply_event_named(money_venue_calendar *state, const calendar_put_name *event, ev_bytes tail);
void money_venue_apply_event_slugged(money_venue_calendar *state, const calendar_put_name *event, ev_bytes tail);
void money_venue_apply_event_removed(money_venue_calendar *state, const calendar_drop_event *event);
void money_venue_apply_event_series_set(money_venue_calendar *state, const calendar_put_event_series *event);
void money_venue_apply_person_added(money_venue_people *state, const people_added *event, ev_bytes tail);
void money_venue_apply_person_named(money_venue_people *state, const people_named *event, ev_bytes tail);
void money_venue_apply_person_email_set(money_venue_people *state, const people_email_set *event, ev_bytes tail);
void money_venue_apply_person_removed(money_venue_people *state, const people_removed *event);
void money_venue_apply_position_set(money_venue_roster *state, const staff_position *event);
void money_venue_apply_defaults_set(money_venue_roster *state, const ev_head *head, const staff_defaults *event,
                                        ev_bytes tail);
void money_venue_apply_row_set(money_venue_roster *state, const staff_shift_row *event);
void money_venue_apply_row_dropped(money_venue_roster *state, const staff_row_drop *event);
void money_venue_apply_event_frozen(money_venue_roster *state, const staff_frozen *event);

#endif
