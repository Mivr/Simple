#include "tools/parity/cases/labour/lbcase_facts.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/calendar/cal/cal.h"

enum {
    BRAND = 1,
    KIND = 1,
    STATUS_PLANNED = 1,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    FACTS_MAX = 256,
    BUSY_NIGHTS = 120,
    
    UUID_BYTES = 40,
    NAME_BYTES = 32
};

typedef struct scene_event {
    const char *uuid;
    const char *date;
    int32_t hour;
    int32_t minutes_long;
    const char *name;
} scene_event;

static const scene_event scene_events[] = {
    {"a2000000-0000-4000-8000-000000000001", "2026-10-30", 22, 480, "Night Oct 30"},
    {"a2000000-0000-4000-8000-000000000002", "2026-11-06", 22, 480, "Friday Night"},
    {"a2000000-0000-4000-8000-000000000003", "2026-11-06", 23, 240, "Late Lounge"},
    {"a2000000-0000-4000-8000-000000000004", "2026-11-07", 22, 480, "Saturday Night"},
    {"a2000000-0000-4000-8000-000000000005", "2026-11-13", 22, 480, "Friday Night"},
    {"a2000000-0000-4000-8000-000000000006", "2026-11-13", 20, 300, "Early Show"},
    {"a2000000-0000-4000-8000-000000000007", "2026-11-20", 22, 480, "Friday Night"},
    {"a2000000-0000-4000-8000-000000000008", "2026-11-10", 22, 480, "Tuesday Night"},
    {"a2000000-0000-4000-8000-000000000009", "2026-12-01", 22, 240, "Short Tuesday"},
    {"a2000000-0000-4000-8000-000000000010", "2026-12-04", 22, 480, "Friday Night"},
    {"a2000000-0000-4000-8000-000000000011", "2026-12-05", 22, 480, "Saturday Night"},
    {"a2000000-0000-4000-8000-000000000012", "2026-12-11", 22, 480, "Friday Night"},
    {"a2000000-0000-4000-8000-000000000013", "2026-12-12", 22, 480, "Saturday Night"},
    {"a2000000-0000-4000-8000-000000000014", "2026-12-18", 22, 480, "Friday Night"},
    {"a2000000-0000-4000-8000-000000000015", "2026-12-19", 22, 480, "Saturday Night"},
    {"a2000000-0000-4000-8000-000000000016", "2026-12-25", 22, 480, "Friday Night"},
    {"a2000000-0000-4000-8000-000000000017", "2026-12-26", 22, 480, "Saturday Night"},
    {"a2000000-0000-4000-8000-000000000018", "2026-12-03", 20, 300, "Thursday Show"},
    {"a2000000-0000-4000-8000-000000000019", "2026-12-10", 20, 300, "Thursday Show"},
    {"a2000000-0000-4000-8000-000000000020", "2026-12-17", 20, 300, "Thursday Show"},
    {"a2000000-0000-4000-8000-000000000021", "2026-12-24", 20, 300, "Eve Show"},
    {"a2000000-0000-4000-8000-000000000022", "2026-12-27", 20, 300, "Sunday Show"},
    {"a2000000-0000-4000-8000-000000000023", "2026-12-05", 14, 240, "Saturday Matinee"},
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

static bool core_fact(ev_t *event, const scene_event *scene, int32_t day) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    core.start_utc = eutime_local_to_utc(day, scene->hour * SECONDS_PER_HOUR, CLUB_UTC_OFFSET_S);
    core.end_utc = core.start_utc + (int64_t)scene->minutes_long * SECONDS_PER_MINUTE;
    core.brand = BRAND;
    core.status = STATUS_PLANNED;
    core.kind = KIND;
    return uuid_of(scene->uuid, core.id) && put_fact(event, CAL_EVENT_SET, &core, sizeof core);
}

static bool name_fact(ev_t *event, const scene_event *scene) {
    cal_event_text_t named;
    memset(&named, 0, sizeof named);
    copy_text(named.text, sizeof named.text, scene->name);
    return uuid_of(scene->uuid, named.id) && put_fact(event, CAL_EVENT_NAMED, &named, sizeof named);
}

static bool event_facts(ev_t *events, size_t *count, const scene_event *scene) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(scene->date), &day)) {
        return false;
    }
    return core_fact(&events[(*count)++], scene, day) && name_fact(&events[(*count)++], scene);
}

static bool scene_facts(ev_t *events, size_t *count) {
    *count = 0;
    for (size_t index = 0; index < sizeof scene_events / sizeof scene_events[0]; index++) {
        if (!event_facts(events, count, &scene_events[index])) {
            return false;
        }
    }
    return true;
}

static bool busy_event(ev_t *events, size_t *count, int32_t night) {
    char uuid[UUID_BYTES];
    char name[NAME_BYTES];
    int32_t first = 0;
    scene_event busy = {uuid, "2026-11-01", 18, 240, name};
    if (!eutime_day_from_text(core_str_from_cstr(busy.date), &first)) {
        return false;
    }
    (void)snprintf(uuid, sizeof uuid, "b0000000-0000-4000-8000-%012d", (int)night + 1);
    (void)snprintf(name, sizeof name, "Busy Night %d", (int)night + 1);
    return core_fact(&events[(*count)++], &busy, first + night) && name_fact(&events[(*count)++], &busy);
}

static bool busy_facts(ev_t *events, size_t *count) {
    *count = 0;
    for (int32_t night = 0; night < BUSY_NIGHTS; night++) {
        if (!busy_event(events, count, night)) {
            return false;
        }
    }
    return true;
}

static bool facts_of(lbcase_facts_kind kind, ev_t *events, size_t *count) {
    *count = 0;
    if (kind == LBCASE_FACTS_SCENE) {
        return scene_facts(events, count);
    }
    return kind == LBCASE_FACTS_BUSY && busy_facts(events, count);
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

bool lbcase_facts_append(ports_kfs_t files, core_str_t name, lbcase_facts_kind kind) {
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

size_t lbcase_facts_count(lbcase_facts_kind kind) {
    size_t count = 0;
    return facts_of(kind, fact_room, &count) ? count : 0;
}
