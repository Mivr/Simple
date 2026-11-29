#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/d1/joint/tests/d1joint.h"

enum { HOUR_S = 3600, MILLIS = 1000, CREATED_FROM_S = DJ_NOW - 20 * DJ_DAY_S };

static const char *const k_series_names[DJ_SERIES] = {"Джаз вечери", "Танго седмица", "Кино клуб", "Лекции по история",
                                                      "Нощни партита"};
static const uint8_t k_series_kinds[DJ_SERIES] = {1, 2, 3, 0, 1};
static const char k_long_note[] =
    "Рожден ден, торта в 22:00, моля свещи и тиха музика до полунощ; гостите идват "
    "от гарата и може да закъснеят.";
static const char k_short_note[] = "Маса до прозореца";
static const char k_reason[] = "Гостът се обади, отказва";

void dj_id(uint8_t kind_class, uint8_t tag, uint8_t ident[16]) {
    memset(ident, 0, 16);
    ident[0] = kind_class;
    ident[1] = tag;
    ident[6] = 0x40;
    ident[8] = 0x80;
    ident[15] = (uint8_t)(kind_class ^ tag);
}

size_t dj_id_text(const uint8_t ident[16], char text[DJ_UUID_ROOM]) {
    return club_id_to_uuid_text(ident, text, DJ_UUID_ROOM);
}

static void put_two(core_buf_t *out, int64_t value) {
    core_buf_put_char(out, (char)('0' + value / 10 % 10));
    core_buf_put_char(out, (char)('0' + value % 10));
}

size_t dj_time_text(int64_t millis, bool precise, uint8_t zone, char out[DJ_TIME_ROOM]) {
    core_buf_t text;
    int64_t seconds = millis / MILLIS, of_day = seconds % DJ_DAY_S;
    if (!core_buf_init(&text, out, DJ_TIME_ROOM)) return 0;
    text.len = eutime_day_to_text((int32_t)(seconds / DJ_DAY_S), out, DJ_TIME_ROOM);
    core_buf_put_char(&text, 'T');
    put_two(&text, of_day / HOUR_S);
    core_buf_put_char(&text, ':');
    put_two(&text, of_day / 60 % 60);
    core_buf_put_char(&text, ':');
    put_two(&text, of_day % 60);
    if (precise) {
        core_buf_put_char(&text, '.');
        core_buf_put_char(&text, (char)('0' + millis % MILLIS / 100));
        put_two(&text, millis % 100);
    }
    if (zone == DJ_ZONE_Z) core_buf_put_char(&text, 'Z');
    if (zone == DJ_ZONE_OFFSET) core_buf_put_str(&text, core_str_from_cstr("+00:00"));
    return core_buf_overflow(&text) ? 0 : text.len;
}

size_t dj_key_text(int64_t millis, char out[DJ_TIME_ROOM]) { return dj_time_text(millis, true, DJ_ZONE_NONE, out); }

static bool digits(const char *text, size_t count, int64_t *value) {
    *value = 0;
    for (size_t pos = 0; pos < count; pos++) {
        if (text[pos] < '0' || text[pos] > '9') return false;
        *value = *value * 10 + (text[pos] - '0');
    }
    return true;
}

bool dj_parse_seconds(core_str_t text, int64_t *millis) {
    int32_t day;
    int64_t hour, minute, second;
    if (text.len != 20 || text.ptr[10] != 'T' || text.ptr[19] != 'Z') return false;
    if (!eutime_day_from_text((core_str_t){text.ptr, 10}, &day)) return false;
    if (!digits(text.ptr + 11, 2, &hour) || !digits(text.ptr + 14, 2, &minute) || !digits(text.ptr + 17, 2, &second)) {
        return false;
    }
    *millis = (((int64_t)day * DJ_DAY_S) + hour * HOUR_S + minute * 60 + second) * MILLIS;
    return true;
}

bool dj_parse_arrival(const char *text, uint16_t *minutes) {
    int64_t hour, minute;
    if (strlen(text) != 5 || text[2] != ':' || !digits(text, 2, &hour) || !digits(text + 3, 2, &minute)) return false;
    *minutes = (uint16_t)(hour * 60 + minute);
    return true;
}

static void numbered_with(char *out, size_t cap, const char *head, uint8_t number, const char *tail) {
    core_buf_t text;
    (void)core_buf_init(&text, out, cap);
    core_buf_put_str(&text, core_str_from_cstr(head));
    put_two(&text, number);
    core_buf_put_str(&text, core_str_from_cstr(tail));
    core_buf_put_char(&text, '\0');
}

static void numbered(char *out, size_t cap, const char *head, uint8_t number) {
    numbered_with(out, cap, head, number, "");
}

static void seed_series(void) {
    for (uint8_t index = 0; index < DJ_SERIES; index++) {
        dj_series_t *series = &dj_site.series[dj_site.n_series++];
        dj_id(DJ_KIND_CLASS_SERIES, (uint8_t)(index + 1), series->ident);
        series->kind = k_series_kinds[index];
        memcpy(series->name, k_series_names[index], strlen(k_series_names[index]));
    }
}

static void seed_event(uint8_t tag) {
    dj_event_t *event = &dj_site.events[dj_site.n_events++];
    dj_id(DJ_KIND_CLASS_EVENT, tag, event->ident);
    event->start_utc = DJ_NOW + ((int64_t)tag - 12) * DJ_DAY_S + 8 * HOUR_S;
    event->end_utc = event->start_utc + 6 * HOUR_S;
    event->brand = tag % 3 == 0 ? 2 : 1;
    event->extra = tag % 5 == 0 ? (uint8_t)(event->brand == 1 ? 2 : 1) : 0;
    event->status = tag % 7 == 3 ? 3 : (tag % 11 == 4 ? 0 : 1);
    event->sold_out = tag % 4 == 1;
    event->series = tag % 6 < DJ_SERIES ? (int8_t)(tag % 6) : (int8_t)-1;
    numbered(event->name, sizeof event->name, tag % 8 == 2 ? "Late  Show " : "Invented Night ", tag);
}

static void seed_texts(dj_row_t *row, uint8_t tag) {
    numbered(row->text[RESV_TEXT_NAME - 1], DJ_TEXT_BYTES, "Гост Тестов ", tag);
    if (tag % 4 != 0) numbered(row->text[RESV_TEXT_PHONE - 1], DJ_TEXT_BYTES, "+000 000 00", tag);
    if (tag % 5 != 0) numbered_with(row->text[RESV_TEXT_EMAIL - 1], DJ_TEXT_BYTES, "guest.", tag, "@example.com");
    if (tag % 3 == 0) memcpy(row->text[RESV_TEXT_NOTES - 1], k_long_note, sizeof k_long_note);
    if (tag % 3 == 1) memcpy(row->text[RESV_TEXT_NOTES - 1], k_short_note, sizeof k_short_note);
    if (row->cancelled) memcpy(row->text[RESV_TEXT_REASON - 1], k_reason, sizeof k_reason);
}

static void seed_row(uint8_t tag) {
    dj_row_t *row = &dj_site.rows[dj_site.n_rows++];
    int64_t created = (CREATED_FROM_S + (int64_t)tag * 5400) * MILLIS;
    dj_id(DJ_KIND_CLASS_ROW, tag, row->ident);
    dj_id(DJ_KIND_CLASS_EVENT, (uint8_t)((tag * 7) % DJ_EVENTS + 1), row->event);
    numbered(row->table, sizeof row->table, "T", tag);
    row->party = 1 + tag % 8;
    numbered(row->arrival, sizeof row->arrival, tag % 5 == 0 ? "19:" : "21:", (uint8_t)((tag * 7) % 60));
    if (tag % 3 != 2) memcpy(row->lang, tag % 3 == 0 ? "bg" : "en", 2);
    row->created_precise = tag % 2 == 0;
    row->updated_precise = row->created_precise;
    row->created_ms = created + (row->created_precise ? (int64_t)tag * 37 % MILLIS : 0);
    row->updated_ms = row->created_ms + (int64_t)tag * 61 * MILLIS;
    if (tag >= 21 && tag <= 24) {
        row->updated_ms = ((int64_t)CREATED_FROM_S + 3 * DJ_DAY_S) * MILLIS + (row->updated_precise ? 250 : 0);
    }
    row->cancelled = tag % 9 == 4;
    if (row->cancelled) row->cancelled_ms = (row->created_ms / MILLIS + 2 * HOUR_S) * MILLIS;
    seed_texts(row, tag);
}

void dj_seed(void) {
    seed_series();
    for (uint8_t tag = 1; tag <= DJ_EVENTS; tag++) seed_event(tag);
    for (uint8_t tag = 1; tag <= DJ_RESERVATIONS; tag++) seed_row(tag);
}

dj_row_t *dj_row_by_id(const uint8_t ident[16]) {
    for (size_t index = 0; index < dj_site.n_rows; index++) {
        if (!dj_site.rows[index].gone && memcmp(dj_site.rows[index].ident, ident, 16) == 0) return &dj_site.rows[index];
    }
    return NULL;
}

dj_row_t *dj_row_of(uint8_t tag) {
    uint8_t ident[16];
    dj_id(DJ_KIND_CLASS_ROW, tag, ident);
    return dj_row_by_id(ident);
}

dj_event_t *dj_event_of(uint8_t tag) {
    uint8_t ident[16];
    dj_id(DJ_KIND_CLASS_EVENT, tag, ident);
    for (size_t index = 0; index < dj_site.n_events; index++) {
        if (memcmp(dj_site.events[index].ident, ident, 16) == 0) return &dj_site.events[index];
    }
    return NULL;
}

size_t dj_live_rows(void) {
    size_t count = 0;
    for (size_t index = 0; index < dj_site.n_rows; index++) count += dj_site.rows[index].gone ? 0u : 1u;
    return count;
}
