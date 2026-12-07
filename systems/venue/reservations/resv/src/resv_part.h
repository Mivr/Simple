#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_SRC_RESV_PART_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_SRC_RESV_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/venue/reservations/resv/resv.h"

enum { RESV_ID_BYTES = 16, RESV_CANDIDATES = RESV_RECORDS_CAP + RESV_ENTRIES_CAP, RESV_TEXTS_TAIL = 1440 };

typedef struct resv_texts {
    uint16_t lengths[RESV_TEXT_FIELDS];
    const unsigned char *bytes;
} resv_texts;

typedef struct resv_owner {
    const uint8_t *identity;
    uint8_t kind;
    uint8_t reserved[7];
} resv_owner;

typedef struct resv_plan {
    uint32_t used;
    uint16_t lengths[RESV_TEXT_FIELDS];
    bool exists;
} resv_plan;

enum { RESV_TEXT_NONE = 0, RESV_TEXT_SAME = 1, RESV_TEXT_WRITE = 2, RESV_TEXT_REFUSED = 3 };

typedef struct resv_put_run {
    const resv_book *book;
    const reservations_core *event;
    const resv_record *record;
    resv_texts texts;
    resv_core core;
    uint8_t actions[RESV_TEXT_FIELDS];
    uint8_t reasons[RESV_TEXT_FIELDS];
    bool changes_core;
} resv_put_run;

bool resv_same_id(const uint8_t *left, const uint8_t *right);
bool resv_bytes_zero(const void *bytes, size_t count);
bool resv_padded_text_ok(const char *text, size_t cap);
bool resv_text_ok(const unsigned char *text, size_t length);
bool resv_lang_letters(const char *lang);
int64_t resv_seconds_of(int64_t time_us);

uint32_t resv_record_at(const resv_book *book, const uint8_t *identity);
uint32_t resv_free_record_at(const resv_book *book);
uint32_t resv_entry_at(const resv_book *book, uint32_t change);
uint32_t resv_free_entry_at(const resv_book *book);
void resv_change_owner(uint8_t *owner, uint32_t change);

uint8_t resv_text_bit(uint8_t field);
uint8_t resv_field_bit_of_text(uint8_t field);
uint8_t resv_field_bits_of_texts(uint8_t texts);
uint8_t resv_covered_texts(uint8_t fields);
uint16_t resv_text_max(uint8_t field);
bool resv_texts_read(resv_texts *texts, const uint16_t *lengths, const unsigned char *bytes, uint32_t total);
core_str_t resv_texts_field(const resv_texts *texts, uint8_t field);

uint32_t resv_blob_at(const resv_book *book, const uint8_t *owner, uint8_t kind);
uint32_t resv_blob_size(const resv_book *book, uint32_t offset);
uint16_t resv_blob_length(const resv_book *book, uint32_t offset, uint8_t field);
core_str_t resv_blob_text(const resv_book *book, const uint8_t *owner, uint8_t kind, uint8_t field);
core_str_t resv_entry_text(const resv_book *book, const resv_entry *entry, uint8_t field);
bool resv_blob_write(resv_book *book, const resv_owner *owner, uint8_t field, core_str_t text);
void resv_blob_remove(resv_book *book, const uint8_t *owner, uint8_t kind);
void resv_blob_take_change(resv_book *book, uint32_t change, const uint8_t *record, uint8_t covered);
uint32_t resv_pool_move_to_end(resv_book *book, uint32_t offset);
void resv_pool_reverse(uint8_t *bytes, size_t count);
void resv_pool_set_text(resv_book *book, uint32_t offset, uint8_t field, core_str_t text);
void resv_pool_drop_if_empty(resv_book *book, uint32_t offset);
void resv_pool_set_length(resv_book *book, uint32_t offset, uint8_t field, size_t length);
size_t resv_pool_before(const resv_book *book, uint32_t offset, uint8_t field);

void resv_plan_of(const resv_book *book, const uint8_t *owner, uint8_t kind, resv_plan *plan);
bool resv_plan_fits(const resv_plan *plan, uint8_t field, uint32_t length);
void resv_plan_write(resv_plan *plan, uint8_t field, uint32_t length);

void resv_count_up(uint32_t *counter);
void resv_core_of(const reservations_core *event, resv_core *core);
resv_record *resv_claim_record(resv_book *book, const uint8_t *identity);
void resv_store_texts(resv_book *book, const resv_owner *owner, uint8_t bits, const resv_texts *texts);

reservations_rejected resv_rejection(const uint8_t *identity, uint16_t command, uint8_t reason);
bool resv_put_emit_core_or_texts(const resv_put_run *run, ev_out *out);
bool resv_put_emit_refusals(const resv_put_run *run, ev_out *out);
void resv_put_emit_outside(const resv_put_run *run, ev_out *out);

void resv_core_from_booking(const resv_request *request, uint8_t status, resv_core *core);
void resv_apply_request(const resv_request *request, resv_core *core, int64_t *cancelled_utc);
const resv_entry *resv_next_of(const resv_book *book, const uint8_t *identity, uint32_t after);
uint8_t resv_waiting_fields(const resv_book *book, const uint8_t *identity);
bool resv_view_of(const resv_book *book, const resv_record *record, const uint8_t *identity, resv_view_row *out);
uint8_t resv_missing_of(const resv_book *book, const resv_view_row *row);
bool resv_candidate_view(const resv_book *book, uint32_t candidate, resv_view_row *out);
bool resv_is_booking_base(const resv_book *book, const resv_entry *entry);
bool resv_texts_complete(const resv_book *book, const resv_entry *entry);
bool resv_entry_ready(const resv_book *book, const resv_entry *entry);
uint32_t resv_bookings_waiting(const resv_book *book);

#endif
