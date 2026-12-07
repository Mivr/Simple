#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_SRC_OUTSIDE_VENUE_PART_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_SRC_OUTSIDE_VENUE_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/shared/outside_venue/outside_venue.h"

enum {
    OUTSIDE_VENUE_NOT_FOUND = 0x7FFFFFFF,
    OUTSIDE_VENUE_OWNER_CHANGE = 2,
    OUTSIDE_VENUE_MICROSECONDS = 1000000
};

typedef struct outside_venue_texts {
    uint16_t lengths[OUTSIDE_VENUE_TEXT_FIELDS];
    const unsigned char *bytes;
} outside_venue_texts;

bool outside_venue_same_id(const uint8_t *left, const uint8_t *right);
bool outside_venue_id_is_zero(const uint8_t *identity);
void outside_venue_count_up(uint32_t *counter);

uint32_t outside_venue_find_event(const outside_venue_calendar *calendar, const uint8_t *identity);
uint32_t outside_venue_find_series(const outside_venue_calendar *calendar, const uint8_t *identity);
bool outside_venue_has_core(const outside_venue_event *entry);
bool outside_venue_text_fits(uint32_t bytes, uint32_t limit, ev_bytes tail);
void outside_venue_copy_text(char *place, size_t cap, const unsigned char *text, uint32_t bytes);
outside_venue_event *outside_venue_entry_or_new(outside_venue_calendar *calendar, const uint8_t *identity);
size_t outside_venue_insert_by_start(const outside_venue_event *entry, const outside_venue_event **out, size_t count,
                                     size_t cap);

uint32_t outside_venue_record_at_id(const outside_venue_reservations *book, const uint8_t *identity);
uint32_t outside_venue_free_record(const outside_venue_reservations *book);
uint32_t outside_venue_entry_at(const outside_venue_reservations *book, uint32_t change);
uint32_t outside_venue_free_entry(const outside_venue_reservations *book);
outside_venue_record *outside_venue_claim_record(outside_venue_reservations *book, const uint8_t *identity);
int64_t outside_venue_seconds_of(int64_t time_us);

uint8_t outside_venue_text_bit(uint8_t field);
uint16_t outside_venue_text_max(uint8_t field);
bool outside_venue_texts_read(outside_venue_texts *texts, const uint16_t *lengths, ev_bytes tail);
core_str_t outside_venue_texts_field(const outside_venue_texts *texts, uint8_t field);

uint32_t outside_venue_blob_at(const outside_venue_reservations *book, uint32_t change);
void outside_venue_blob_remove(outside_venue_reservations *book, uint32_t change);
void outside_venue_blob_store(outside_venue_reservations *book, uint32_t change, uint8_t declared,
                              const outside_venue_texts *texts);
core_str_t outside_venue_entry_text(const outside_venue_reservations *book, const outside_venue_entry *entry,
                                    uint8_t field);

void outside_venue_apply_request(const outside_venue_request *request, outside_venue_core *core);
uint8_t outside_venue_waiting_fields(const outside_venue_reservations *book, const uint8_t *identity);
bool outside_venue_is_booking_base(const outside_venue_reservations *book, const outside_venue_entry *entry);
bool outside_venue_entry_ready(const outside_venue_reservations *book, const outside_venue_entry *entry);
uint32_t outside_venue_bookings_waiting(const outside_venue_reservations *book);

void outside_venue_apply_event_set(outside_venue_calendar *state, const calendar_event_set *event);
void outside_venue_apply_event_text(outside_venue_calendar *state, const calendar_put_name *event, ev_bytes tail,
                                    bool slug);
void outside_venue_apply_event_removed(outside_venue_calendar *state, const calendar_drop_event *event);
void outside_venue_apply_event_series_set(outside_venue_calendar *state, const calendar_put_event_series *event);
void outside_venue_apply_series_set(outside_venue_calendar *state, const calendar_put_series *event, ev_bytes tail);
void outside_venue_apply_series_removed(outside_venue_calendar *state, const calendar_drop_series *event);

void outside_venue_apply_requested(outside_venue_reservations *state, const ev_head *head,
                                   const reservations_requested *event, ev_bytes tail);
void outside_venue_apply_applied(outside_venue_reservations *state, const reservations_outcome *event);
void outside_venue_apply_failed(outside_venue_reservations *state, const reservations_outcome *event);
void outside_venue_apply_forgotten(outside_venue_reservations *state, const reservations_forgotten *event);
void outside_venue_apply_set(outside_venue_reservations *state, const reservations_core *event);
void outside_venue_apply_removed(outside_venue_reservations *state, const reservations_removal *event);

#endif
