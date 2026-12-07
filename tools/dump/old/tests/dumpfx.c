#include <stdint.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/people/people/people.h"
#include "systems/club/reservations/resv/resv.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { FACTS_MAX = 2048, LINES_MAX = 2048, TEXT_BYTES = 1048576, ID_BYTES = 16 };

static cal_slice_t calendar_slice;
static people_slice_t people_slice;
static resv_slice_t reservation_slice;
static resv_texts_t texts_slice;
static unsigned char sync_slices[FX_SYNC_ROWS][16];
static uint8_t forgotten_slice = 255;
static uint8_t texts_mask;
static uint8_t request_texts;
static ev_t facts[FACTS_MAX];
static size_t fact_count;
static char text[TEXT_BYTES];
static size_t text_used;
static size_t offsets[LINES_MAX];
static size_t line_total;
static size_t refuse_limit = SIZE_MAX;
static dump_old_writer writer;
static _Alignas(8) unsigned char log_io[DLOG_REC_BYTES * 8];
static const uint8_t sync_ids[FX_SYNC_ROWS] = {CLUB_SLICE_ICASH, CLUB_SLICE_D1, CLUB_SLICE_ACCESS, CLUB_SLICE_VIVA};

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *rows = type >> 8 == 1 ? cal_types : resv_types;
    if (fx_money_type(type)) return fx_money_row(type);
    if (fx_venue_type(type)) return fx_venue_row(type);
    if (fx_notify_type(type)) return fx_notify_row(type);
    size_t count = type >> 8 == 1 ? cal_n_types : resv_n_types;
    if (type >> 8 == 2) return people_type(type);
    for (size_t index = 0; index < count; index++) {
        if (rows[index].id == type) return &rows[index];
    }
    return NULL;
}

static void fold_into_slices(const ev_t *event) {
    if (fx_money_type(event->h.type)) return;
    switch (event->h.type >> 8) {
    case 1: cal_fold(&calendar_slice, event); break;
    case 2: people_fold(&people_slice, event); break;
    case 3:
    case 6: fx_venue_fold(event); break;
    case 0x0B: fx_notify_fold(event); break;
    default:
        resv_fold(&reservation_slice, event);
        resv_texts_fold(&texts_slice, event);
        break;
    }
}

void dump_old_fx_reset(void) {
    memset(&calendar_slice, 0, sizeof calendar_slice);
    memset(&people_slice, 0, sizeof people_slice);
    memset(&reservation_slice, 0, sizeof reservation_slice);
    memset(&texts_slice, 0, sizeof texts_slice);
    memset(sync_slices, 0, sizeof sync_slices);
    fx_venue_reset();
    fx_notify_reset();
    forgotten_slice = 255;
    texts_mask = 0;
    request_texts = 0;
    fact_count = 0;
    refuse_limit = SIZE_MAX;
    fx_clear_lines();
}

bool fx_fact(uint16_t type, const void *payload, size_t size) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (fact_count == FACTS_MAX || !ev_put(&event, row_of(type), payload, size)) return false;
    event.h.seq = fact_count + 1u;
    facts[fact_count++] = event;
    fold_into_slices(&event);
    return true;
}

static void fill_id(uint8_t identifier[ID_BYTES], unsigned number) {
    memset(identifier, 0, ID_BYTES);
    identifier[0] = 0xa5;
    identifier[ID_BYTES - 1u] = (uint8_t)number;
}

static void copy_text(char *into, size_t capacity, const char *from) {
    size_t length = strlen(from);
    memcpy(into, from, length < capacity ? length : capacity);
}

void fx_brand(uint8_t brand, const char *name, const char *url) {
    cal_brand_t payload;
    memset(&payload, 0, sizeof payload);
    payload.brand = brand;
    copy_text(payload.name, sizeof payload.name, name);
    copy_text(payload.url_base, sizeof payload.url_base, url);
    fx_fact(CAL_BRAND_SET, &payload, sizeof payload);
}

static void calendar_text(uint16_t type, unsigned number, const char *words) {
    cal_event_text_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.id, number);
    copy_text(payload.text, sizeof payload.text, words);
    fx_fact(type, &payload, sizeof payload);
}

void fx_event(unsigned number, int64_t start, const char *name, const char *slug) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    fill_id(core.id, number);
    core.start_utc = start;
    core.end_utc = start + 3600;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    fx_fact(CAL_EVENT_SET, &core, sizeof core);
    calendar_text(CAL_EVENT_NAMED, number, name);
    calendar_text(CAL_EVENT_SLUGGED, number, slug);
}

void fx_remove_event(unsigned number) {
    cal_event_id_t payload;
    fill_id(payload.id, number);
    fx_fact(CAL_EVENT_REMOVED, &payload, sizeof payload);
}

void fx_series(unsigned number, const char *name) {
    cal_series_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.id, number);
    copy_text(payload.name, sizeof payload.name, name);
    fx_fact(CAL_SERIES_SET, &payload, sizeof payload);
}

void fx_event_series(unsigned event, unsigned series) {
    cal_event_series_t payload;
    fill_id(payload.id, event);
    fill_id(payload.series, series);
    fx_fact(CAL_EVENT_SERIES_SET, &payload, sizeof payload);
}

void fx_calendar_rejected(unsigned number) {
    cal_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.id, number);
    payload.reason = CAL_REJECT_BAD_TIME;
    fx_fact(CAL_REJECTED, &payload, sizeof payload);
}

static void person_text(uint16_t type, uint32_t person, const char *words) {
    people_text_t payload;
    memset(&payload, 0, sizeof payload);
    payload.person = person;
    copy_text(payload.text, sizeof payload.text, words);
    fx_fact(type, &payload, sizeof payload);
}

void fx_person(uint32_t person, const char *name, const char *email) {
    person_text(PEOPLE_ADDED, person, name);
    person_text(PEOPLE_EMAIL_SET, person, email);
}

void fx_rename_person(uint32_t person, const char *name) {
    person_text(PEOPLE_NAMED, person, name);
}

void fx_remove_person(uint32_t person) {
    people_ref_t payload = {person, 0};
    fx_fact(PEOPLE_REMOVED, &payload, sizeof payload);
}

void fx_people_rejected(uint32_t person) {
    people_rejected_t payload = {person, 0, PEOPLE_RENAME, PEOPLE_REJECT_NO_PERSON, 0};
    fx_fact(PEOPLE_REJECTED, &payload, sizeof payload);
}

void fx_request_texts(uint8_t mask) {
    request_texts = mask;
}

void fx_texts_mask(uint8_t mask) {
    texts_mask = mask;
}

void fx_reservation(unsigned number, unsigned event, const char *table, uint8_t party) {
    resv_core_t core;
    memset(&core, 0, sizeof core);
    fill_id(core.id, number);
    fill_id(core.event, event);
    copy_text(core.table, sizeof core.table, table);
    core.created_utc = FX_FIRST_NIGHT + (int64_t)number;
    core.updated_utc = core.created_utc + 60;
    core.arrival_min = 1290;
    core.party = party;
    core.status = RESV_ACTIVE;
    core.texts = texts_mask;
    memcpy(core.lang, "bg", 2);
    fx_fact(RESV_SET, &core, sizeof core);
}

void fx_reservation_text(unsigned number, uint8_t field, const char *words) {
    textparts_part_t part;
    size_t count = textparts_count((core_str_t){words, strlen(words)});
    for (size_t index = 0; index < count; index++) {
        memset(&part, 0, sizeof part);
        textparts_make((core_str_t){words, strlen(words)}, index, &part);
        fill_id(part.owner, number);
        part.field = field;
        fx_fact(RESV_TEXT_SET, &part, sizeof part);
    }
}

void fx_cancel_reservation(unsigned number, int64_t when) {
    resv_cancelled_t payload = {{0}, when};
    fill_id(payload.id, number);
    fx_fact(RESV_CANCELLED_AT, &payload, sizeof payload);
}

void dump_old_fx_request(unsigned change, unsigned reservation, uint8_t kind, uint8_t fields) {
    resv_request_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.resv, reservation);
    fill_id(payload.event, 1);
    copy_text(payload.table, sizeof payload.table, "t-9");
    payload.at_utc = FX_FIRST_NIGHT + 500;
    payload.person = 3;
    payload.change = change;
    payload.arrival_min = 1200;
    payload.kind = kind;
    payload.fields = fields;
    payload.party = 4;
    payload.texts = request_texts;
    memcpy(payload.lang, "en", 2);
    fx_fact(RESV_REQUESTED, &payload, sizeof payload);
}

static void outcome(uint16_t type, unsigned change, const char *reason) {
    resv_outcome_t payload;
    memset(&payload, 0, sizeof payload);
    payload.change = change;
    payload.applies = 1;
    copy_text(payload.reason, sizeof payload.reason, reason);
    fx_fact(type, &payload, sizeof payload);
}

void fx_fail_change(unsigned change, const char *reason) {
    outcome(RESV_FAILED, change, reason);
}

void fx_apply_change(unsigned change) {
    outcome(RESV_APPLIED, change, "");
}

void fx_reservations_rejected(unsigned number) {
    resv_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.id, number);
    payload.command = RESV_PUT;
    payload.reason = RESV_REJECT_BAD_FIELD;
    fx_fact(RESV_REJECTED, &payload, sizeof payload);
}

static const void *slice_of(const void *context, uint8_t slice, size_t *bytes) {
    (void)context;
    *bytes = 0;
    if (slice == forgotten_slice) return NULL;
    for (size_t row = 0; row < FX_SYNC_ROWS; row++) {
        if (slice != sync_ids[row]) continue;
        *bytes = sizeof sync_slices[row];
        return sync_slices[row];
    }
    if (fx_venue_slice(slice, bytes) != NULL) return fx_venue_slice(slice, bytes);
    if (fx_notify_slice(slice, bytes) != NULL) return fx_notify_slice(slice, bytes);
    switch (slice) {
    case CLUB_SLICE_CALENDAR: *bytes = sizeof calendar_slice; return &calendar_slice;
    case CLUB_SLICE_PEOPLE: *bytes = sizeof people_slice; return &people_slice;
    case RESV_SLICE_CORE: *bytes = sizeof reservation_slice; return &reservation_slice;
    case RESV_SLICE_TEXTS: *bytes = sizeof texts_slice; return &texts_slice;
    default: return NULL;
    }
}

static bool take_line(void *context, core_str_t line) {
    (void)context;
    if (line_total >= refuse_limit || line_total == LINES_MAX || line.len + 1u > TEXT_BYTES - text_used) return false;
    memcpy(text + text_used, line.ptr, line.len);
    text[text_used + line.len] = '\0';
    offsets[line_total++] = text_used;
    text_used += line.len + 1u;
    return true;
}

dump_old_slices fx_slices(void) {
    return (dump_old_slices){NULL, slice_of};
}

dump_old_sink fx_sink(void) {
    return (dump_old_sink){NULL, take_line};
}

dump_old_writer *fx_writer(void) {
    static dump_old_slices slices;
    slices = fx_slices();
    dump_old_writer_init(&writer, &slices, fx_sink());
    return &writer;
}

void fx_dirty_sync(size_t row) {
    sync_slices[row][3] = 1;
}

void fx_forget_slice(uint8_t slice) {
    forgotten_slice = slice;
}

size_t fx_facts(void) {
    return fact_count;
}

void fx_clear_lines(void) {
    text_used = 0;
    line_total = 0;
}

size_t dump_old_fx_line_count(void) {
    return line_total;
}

const char *fx_line(size_t index) {
    return index < line_total ? text + offsets[index] : "";
}

bool fx_has(const char *line) {
    for (size_t index = 0; index < line_total; index++) {
        if (strcmp(fx_line(index), line) == 0) return true;
    }
    return false;
}

size_t fx_count(const char *prefix) {
    size_t found = 0;
    for (size_t index = 0; index < line_total; index++) {
        if (strncmp(fx_line(index), prefix, strlen(prefix)) == 0) found++;
    }
    return found;
}

static size_t index_of(const char *prefix) {
    for (size_t index = 0; index < line_total; index++) {
        if (strncmp(fx_line(index), prefix, strlen(prefix)) == 0) return index;
    }
    return line_total;
}

bool fx_ordered(const char *first, const char *second) {
    return index_of(first) < index_of(second) && index_of(second) < line_total;
}

void fx_refuse_after(size_t lines) {
    refuse_limit = lines;
}

bool fx_write_log(ports_kfs_t files) {
    dlog_t log;
    uint64_t events = 0;
    uint64_t torn = 0;
    if (dlog_open(&log, files, app_log_name(), 1, log_io, sizeof log_io, NULL, NULL, &events, &torn) != DLOG_OK) return false;
    for (size_t index = 0; index < fact_count; index++) {
        if (dlog_append(&log, &facts[index]) != DLOG_OK) return false;
    }
    return true;
}
