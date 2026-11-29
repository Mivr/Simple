#ifndef RESV_SRC_INTERNAL_H
#define RESV_SRC_INTERNAL_H

#include "systems/club/calendar/cal/cal.h"
#include "systems/club/reservations/resv/resv.h"

enum { RESV_NO_SLOT = 0x7FFFFFFF, RESV_ID_BYTES = 16, RESV_CANDIDATES = RESV_CAP + RESV_CHANGES_CAP };

enum { RESV_MODE_NONE = 0, RESV_MODE_CONTINUE = 1, RESV_MODE_START = 2, RESV_MODE_PRIME = 3 };

typedef struct {
    const resv_slice_t *core;
    const resv_texts_t *texts;
    const cal_slice_t *calendar;
    const ev_t *cmd;
    rx_emit_t *out;
} resv_ctx_t;

const ev_type_t *resv_row(uint16_t type);
bool resv_all_zero(const void *bytes, size_t n);
bool resv_same_id(const uint8_t a[RESV_ID_BYTES], const uint8_t b[RESV_ID_BYTES]);
bool resv_padded_text_ok(const char *text, size_t cap);
bool resv_lang_letters(const char lang[2]);

uint32_t resv_record_at(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]);
uint32_t resv_free_record_at(const resv_slice_t *s);
uint32_t resv_change_at(const resv_slice_t *s, uint32_t change);
uint32_t resv_free_change_at(const resv_slice_t *s);
void resv_change_owner(uint8_t owner[RESV_ID_BYTES], uint32_t change);

uint8_t resv_text_bit(uint8_t field);
uint8_t resv_field_bit_of_text(uint8_t field);
uint8_t resv_field_bits_of_texts(uint8_t texts);
size_t resv_text_max(uint8_t field);

void resv_emit(const resv_ctx_t *c, uint16_t type, const void *payload, size_t n);
void resv_reject(const resv_ctx_t *c, const uint8_t id[RESV_ID_BYTES], uint32_t change, uint8_t reason,
                 uint8_t field);

uint32_t resv_blob_at(const resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind);
core_str_t resv_blob_text(const resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind, uint8_t field);
bool resv_blob_fits(const resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind, uint8_t field,
                    size_t new_len);
bool resv_blob_write(resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind, uint8_t field,
                     core_str_t text);
void resv_blob_remove(resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind);
void resv_blob_take_change(resv_texts_t *t, const uint8_t change_owner[RESV_ID_BYTES],
                           const uint8_t record[RESV_ID_BYTES], uint8_t covered_texts);
core_str_t resv_change_text(const resv_texts_t *t, const resv_change_t *c, uint8_t field);

uint8_t resv_text_mode(const resv_texts_t *t, const textparts_part_t *p, uint8_t kind, bool may_prime,
                       size_t *base);
bool resv_part_matches_stored(core_str_t stored, const textparts_part_t *p);

void resv_core_from_booking(const resv_request_t *r, uint8_t status, resv_core_t *core);
void resv_apply_request(const resv_request_t *r, resv_core_t *core, int64_t *cancelled_utc);
const resv_change_t *resv_next_of(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES], uint32_t after);
uint8_t resv_waiting_fields(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]);
bool resv_view_of(const resv_slice_t *s, const resv_record_t *rec, const uint8_t id[RESV_ID_BYTES],
                  resv_view_t *out);
bool resv_candidate_view(const resv_slice_t *s, uint32_t k, resv_view_t *out);
bool resv_is_booking_base(const resv_slice_t *s, const resv_change_t *c);
bool resv_texts_complete(const resv_texts_t *t, const resv_change_t *c);
bool resv_change_ready(const resv_slice_t *s, const resv_texts_t *t, const resv_change_t *c);
uint32_t resv_bookings_waiting(const resv_slice_t *s);
bool resv_table_taken(const resv_slice_t *s, const uint8_t self[RESV_ID_BYTES], const uint8_t event[RESV_ID_BYTES],
                      const char table[RESV_TABLE_BYTES]);

void resv_react_put(const resv_ctx_t *c);
void resv_react_put_cancelled(const resv_ctx_t *c);
void resv_react_drop(const resv_ctx_t *c);
void resv_react_put_text(const resv_ctx_t *c);
void resv_react_request_text(const resv_ctx_t *c);
void resv_react_request(const resv_ctx_t *c);
void resv_react_apply(const resv_ctx_t *c);
void resv_react_fail(const resv_ctx_t *c);
void resv_booking_id(resv_request_t *r);
#endif
