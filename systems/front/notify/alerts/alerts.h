#ifndef SYSTEMS_FRONT_NOTIFY_ALERTS_ALERTS_H
#define SYSTEMS_FRONT_NOTIFY_ALERTS_ALERTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/front/notify/catalog/notify_catalog.h"

enum {
    ALERTS_INDEX_SLOTS = 4096,
    ALERTS_NOTE_POOL = 131072,
    ALERTS_RECORD_BYTES = 96,
    ALERTS_LIST_BYTES = 335896,
    ALERTS_UTC_OFFSET_S = 7200,
    ALERTS_STATE_OPEN = 1,
    ALERTS_STATE_DONE = 2
};

typedef struct alerts_record {
    int64_t raised_utc;
    int64_t done_utc;
    int64_t amount_cents;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    char title[NOTIFY_TITLE_MAX];
    int32_t night;
    uint32_t done_by;
    uint32_t note_at;
    uint16_t kind;
    uint8_t state;
    uint8_t title_bytes;
    uint16_t note_bytes;
    uint8_t reserved[6];
} alerts_record;

typedef struct alerts_list {
    alerts_record records[NOTIFY_CAP];
    uint16_t index[ALERTS_INDEX_SLOTS];
    char pool[ALERTS_NOTE_POOL];
    uint32_t n_records;
    uint32_t n_open;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t n_ignored;
    uint32_t note_used;
} alerts_list;

typedef struct alerts_state {
    alerts_list list;
} alerts_state;

typedef struct alerts_filter {
    int32_t from_day;
    int32_t to_day;
    uint8_t show;
    uint8_t reserved[3];
} alerts_filter;

typedef struct alerts_page {
    uint32_t *ids;
    size_t cap;
    size_t skip;
    size_t matched;
    size_t written;
} alerts_page;

_Static_assert(sizeof(alerts_record) == ALERTS_RECORD_BYTES, "a notification record is 96 bytes");
_Static_assert(offsetof(alerts_record, done_utc) == 8, "alerts_record.done_utc is at 8");
_Static_assert(offsetof(alerts_record, amount_cents) == 16, "alerts_record.amount_cents is at 16");
_Static_assert(offsetof(alerts_record, subject) == 24, "alerts_record.subject is at 24");
_Static_assert(offsetof(alerts_record, title) == 40, "alerts_record.title is at 40");
_Static_assert(offsetof(alerts_record, night) == 72, "alerts_record.night is at 72");
_Static_assert(offsetof(alerts_record, done_by) == 76, "alerts_record.done_by is at 76");
_Static_assert(offsetof(alerts_record, note_at) == 80, "alerts_record.note_at is at 80");
_Static_assert(offsetof(alerts_record, kind) == 84, "alerts_record.kind is at 84");
_Static_assert(offsetof(alerts_record, state) == 86, "alerts_record.state is at 86");
_Static_assert(offsetof(alerts_record, title_bytes) == 87, "alerts_record.title_bytes is at 87");
_Static_assert(offsetof(alerts_record, note_bytes) == 88, "alerts_record.note_bytes is at 88");
_Static_assert(offsetof(alerts_record, reserved) == 90, "alerts_record.reserved is at 90");
_Static_assert(offsetof(alerts_list, index) == 196608, "alerts_list.index is at 196608");
_Static_assert(offsetof(alerts_list, pool) == 204800, "alerts_list.pool is at 204800");
_Static_assert(offsetof(alerts_list, n_records) == 335872, "alerts_list.n_records is at 335872");
_Static_assert(sizeof(alerts_list) == ALERTS_LIST_BYTES, "the notification list is 335,896 bytes");
_Static_assert(sizeof(alerts_state) == ALERTS_LIST_BYTES, "the module state is the list");
_Static_assert(sizeof(alerts_filter) == 12, "alerts_filter has no padding");
_Static_assert(ALERTS_INDEX_SLOTS >= 2 * NOTIFY_CAP, "the index stays at most half full");
_Static_assert((ALERTS_INDEX_SLOTS & (ALERTS_INDEX_SLOTS - 1)) == 0, "the index size is a power of two");
_Static_assert(NOTIFY_CAP <= UINT16_MAX, "a notification number fits an index slot");
_Static_assert(NOTIFY_NOTE_MAX <= UINT16_MAX, "a note length fits 16 bits");

extern const ev_module alerts_module;

bool alerts_kind_known(uint16_t kind);
core_str_t alerts_kind_words(uint16_t kind);
core_str_t alerts_subject_words(uint16_t kind);

bool alerts_raised(const alerts_list *list, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
const alerts_record *alerts_get(const alerts_list *list, uint32_t notification);
core_str_t alerts_title(const alerts_record *record);
core_str_t alerts_note(const alerts_list *list, uint32_t notification);
uint32_t alerts_count(const alerts_list *list);
uint32_t alerts_open_count(const alerts_list *list);
uint32_t alerts_free(const alerts_list *list);
uint32_t alerts_note_room(const alerts_list *list);
bool alerts_list_page(const alerts_list *list, const alerts_filter *filter, alerts_page *page);

#endif
