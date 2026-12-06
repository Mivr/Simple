#include "tools/parity/cases/shifts/shcase_facts.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/calendar/cal/cal.h"

enum { BRAND = 1, KIND = 1, STATUS_PLANNED = 1, STATUS_CANCELLED = 3, SECONDS_PER_HOUR = 3600, SECONDS_PER_MINUTE = 60, FACTS_MAX = 32 };

typedef struct scene_event {
    const char *uuid;
    const char *date;
    int32_t hour;
    int32_t minutes_long;
    const char *name;
    const char *series;
    uint8_t status;
} scene_event;

static const char velvet_series[] = "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d";
static const char quiet_series[] = "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f";
static const char friday_event[] = "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33";

static const scene_event scene_events[] = {
    {friday_event, "2026-12-04", 22, 420, "Velvet Friday", velvet_series, STATUS_PLANNED},
    {"3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99", "2026-12-04", 23, 240, "Late Lounge", NULL, STATUS_PLANNED},
    {"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00", "2026-12-06", 18, 240, "Quiet Sunday", NULL, STATUS_PLANNED},
    {"7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10", "2026-12-11", 22, 420, "Velvet Friday", velvet_series, STATUS_PLANNED},
    {"a1000000-0000-4000-8000-000000000001", "2027-03-27", 22, 420, "Spring Forward", NULL, STATUS_PLANNED},
    {"a1000000-0000-4000-8000-000000000002", "2027-10-30", 22, 540, "Fall Back", NULL, STATUS_PLANNED},
    {"a1000000-0000-4000-8000-000000000003", "2026-12-20", 12, 4320, "Long Weekend", NULL, STATUS_PLANNED},
    {"a1000000-0000-4000-8000-000000000004", "2026-12-13", 18, 240, "Quiet Sunday", NULL, STATUS_CANCELLED},
};

static ev_t fact_room[FACTS_MAX];

static const ev_type_t *row_of(uint16_t type) {
    for (size_t index = 0; index < cal_n_types; index++) {
        if (cal_types[index].id == type) {
            return &cal_types[index];
        }
    }
    return NULL;
}

static bool put_fact(ev_t *event, uint16_t type, const void *payload, size_t size) {
    const ev_type_t *row = row_of(type);
    memset(event, 0, sizeof *event);
    return row != NULL && ev_put(event, row, payload, size);
}

static bool uuid_of(const char *text, uint8_t identifier[CLUB_ID_BYTES]) {
    return club_id_from_uuid_text(identifier, text, strlen(text));
}

static void copy_text(char *into, size_t capacity, const char *text) {
    size_t length = strlen(text);
    memcpy(into, text, length < capacity ? length : capacity);
}

static bool series_fact(ev_t *event, const char *identifier, const char *name) {
    cal_series_t series;
    memset(&series, 0, sizeof series);
    copy_text(series.name, sizeof series.name, name);
    return uuid_of(identifier, series.id) && put_fact(event, CAL_SERIES_SET, &series, sizeof series);
}

static bool core_fact(ev_t *event, const scene_event *scene) {
    cal_event_core_t core;
    int32_t day = 0;
    memset(&core, 0, sizeof core);
    if (!eutime_day_from_text(core_str_from_cstr(scene->date), &day)) {
        return false;
    }
    core.start_utc = eutime_local_to_utc(day, scene->hour * SECONDS_PER_HOUR, CLUB_UTC_OFFSET_S);
    core.end_utc = core.start_utc + (int64_t)scene->minutes_long * SECONDS_PER_MINUTE;
    core.brand = BRAND;
    core.status = scene->status;
    core.kind = KIND;
    return uuid_of(scene->uuid, core.id) && put_fact(event, CAL_EVENT_SET, &core, sizeof core);
}

static bool name_fact(ev_t *event, const scene_event *scene) {
    cal_event_text_t named;
    memset(&named, 0, sizeof named);
    copy_text(named.text, sizeof named.text, scene->name);
    return uuid_of(scene->uuid, named.id) && put_fact(event, CAL_EVENT_NAMED, &named, sizeof named);
}

static bool link_fact(ev_t *event, const scene_event *scene) {
    cal_event_series_t link;
    memset(&link, 0, sizeof link);
    return uuid_of(scene->uuid, link.id) && uuid_of(scene->series, link.series) &&
           put_fact(event, CAL_EVENT_SERIES_SET, &link, sizeof link);
}

static bool remove_fact(ev_t *event, const char *identifier) {
    cal_event_id_t removed;
    memset(&removed, 0, sizeof removed);
    return uuid_of(identifier, removed.id) && put_fact(event, CAL_EVENT_REMOVED, &removed, sizeof removed);
}

static bool event_facts(ev_t *events, size_t *count, const scene_event *scene) {
    bool made = core_fact(&events[(*count)++], scene) && name_fact(&events[(*count)++], scene);
    return made && (scene->series == NULL || link_fact(&events[(*count)++], scene));
}

static bool calendar_facts(ev_t *events, size_t *count) {
    *count = 0;
    if (!series_fact(&events[(*count)++], velvet_series, "Velvet Nights")) {
        return false;
    }
    if (!series_fact(&events[(*count)++], quiet_series, "Quiet Sundays")) {
        return false;
    }
    for (size_t index = 0; index < sizeof scene_events / sizeof scene_events[0]; index++) {
        if (!event_facts(events, count, &scene_events[index])) {
            return false;
        }
    }
    return true;
}

static bool facts_of(shcase_facts_kind kind, ev_t *events, size_t *count) {
    if (kind == SHCASE_FACTS_CALENDAR) {
        return calendar_facts(events, count);
    }
    *count = 1;
    return kind == SHCASE_FACTS_DROP_FRIDAY && remove_fact(&events[0], friday_event);
}

static bool keep_all(void *context, const ev_t *event) {
    (void)context;
    (void)event;
    return true;
}

static bool append_all(dlog_t *log, ev_t *events, size_t count) {
    for (size_t index = 0; index < count; index++) {
        events[index].h.seq = dlog_next_seq(log);
        if (dlog_append(log, &events[index]) != DLOG_OK) {
            return false;
        }
    }
    return true;
}

bool shcase_facts_append(ports_kfs_t files, core_str_t name, shcase_facts_kind kind) {
    static _Alignas(8) unsigned char buffer[DLOG_REC_BYTES * 8];
    static dlog_t log;
    uint64_t seen = 0;
    uint64_t torn = 0;
    size_t count = 0;
    if (!facts_of(kind, fact_room, &count)) {
        return false;
    }
    if (dlog_open(&log, files, name, 1, buffer, sizeof buffer, keep_all, NULL, &seen, &torn) != DLOG_OK || torn != 0) {
        return false;
    }
    return append_all(&log, fact_room, count);
}

size_t shcase_facts_count(shcase_facts_kind kind) {
    size_t count = 0;
    return facts_of(kind, fact_room, &count) ? count : 0;
}
