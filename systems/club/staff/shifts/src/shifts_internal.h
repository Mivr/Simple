#ifndef SHIFTS_SRC_INTERNAL_H
#define SHIFTS_SRC_INTERNAL_H

#include "systems/club/staff/shifts/shifts.h"

enum {
    SHIFTS_NOT_FOUND = 0xFFFF,
    SHIFTS_SLOT_MAX = 255,
    SHIFTS_TEXT_FIRST = 0x20,
    SHIFTS_TEXT_DEL = 0x7F,
    SHIFTS_FIX_KNOWN = SHIFTS_FIX_TIMES | SHIFTS_FIX_PAY
};

typedef struct {
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t source;
    uint32_t person;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
} shifts_item_t;

typedef struct {
    const shifts_slice_t *s;
    const shifts_entry_t *entry;
    const shifts_series_t *defaults;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t state;
} shifts_scope_t;

typedef struct {
    shifts_scope_t scope;
    uint8_t row;
    uint8_t head;
    uint8_t taken;
} shifts_walk_t;

typedef bool (*shifts_visit_fn)(void *ctx, const cal_entry_t *x);

const ev_type_t *shifts_row_of(uint16_t type);

bool shifts_id_is_zero(const uint8_t id[CLUB_ID_BYTES]);
bool shifts_known_event(const cal_entry_t *x);
uint32_t shifts_entry_at(const shifts_slice_t *s, const uint8_t id[CLUB_ID_BYTES]);
const shifts_entry_t *shifts_entry_of(const shifts_slice_t *s, const uint8_t id[CLUB_ID_BYTES]);
uint32_t shifts_free_entry(const shifts_slice_t *s);
uint32_t shifts_free_note(const shifts_slice_t *s);
uint32_t shifts_free_series(const shifts_slice_t *s);
uint32_t shifts_series_at(const shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES]);
uint32_t shifts_note_at(const shifts_slice_t *s, const uint8_t event[CLUB_ID_BYTES], uint8_t position, uint8_t slot);
uint32_t shifts_row_at(const shifts_entry_t *e, uint8_t position, uint8_t slot);
int32_t shifts_position_pay(const shifts_slice_t *s, uint8_t id);
const shifts_series_t *shifts_applying(const shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES], int64_t start_utc);

const shifts_line_t *shifts_find_head(const shifts_series_t *d, uint8_t position, uint8_t slot);
bool shifts_head_at(const shifts_series_t *d, uint8_t head, shifts_item_t *out);
bool shifts_classify(const shifts_scope_t *sc, const shifts_row_t *row, shifts_item_t *out);
void shifts_walk_start(shifts_walk_t *w, const shifts_scope_t *sc);
bool shifts_walk_next(shifts_walk_t *w, shifts_item_t *out);
void shifts_scope_of(const shifts_slice_t *s, const shifts_event_t *ev, shifts_scope_t *out);
void shifts_shift_of(const shifts_scope_t *sc, const shifts_item_t *it, shifts_shift_t *out);
bool shifts_scope_for(const shifts_slice_t *s, const cal_slice_t *cal, const uint8_t id[CLUB_ID_BYTES],
                      shifts_scope_t *out);

bool shifts_text_ok(const char *text, size_t n);
size_t shifts_text_len(const char *text, size_t cap);
bool shifts_name_ok(const char *name, size_t n);
bool shifts_same_name(const char *a, size_t a_len, const char *b, size_t b_len);
bool shifts_all_zero(const void *p, size_t n);

void shifts_scan(const cal_slice_t *cal, int64_t from_utc, int64_t to_utc, shifts_visit_fn visit, void *ctx);

void shifts_emit(rx_emit_t *out, const ev_t *cmd, uint16_t type, const void *payload, size_t n);

void shifts_fold_row_set(shifts_slice_t *s, const ev_t *e);
void shifts_fold_row_dropped(shifts_slice_t *s, const ev_t *e);
void shifts_fold_frozen(shifts_slice_t *s, const ev_t *e);
void shifts_fold_defaults(shifts_slice_t *s, const ev_t *e);
void shifts_stage_into(shifts_staging_t *g, const shifts_stage_t *st);
bool shifts_staging_matches(const shifts_staging_t *g, const shifts_commit_t *c);
unsigned shifts_staged_heads(const shifts_staging_t *g, uint8_t total);
void shifts_count_unapplied(shifts_slice_t *s);
void shifts_count_up(uint32_t *n);
void shifts_count_down(uint32_t *n);
void shifts_drop_note(shifts_slice_t *s, const uint8_t event[CLUB_ID_BYTES], uint8_t position, uint8_t slot);
void shifts_drop_stale_notes(shifts_slice_t *s, uint32_t at);
#endif
