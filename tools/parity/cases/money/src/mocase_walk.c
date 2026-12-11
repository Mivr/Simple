#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/calendar/cal/cal.h"
#include "tools/parity/cases/money/mocase_walk.h"

enum { BRAND = 1, KIND = 1, SECONDS_PER_HOUR = 3600, SECONDS_PER_MINUTE = 60 };

bool mocase_day_of(const char *date, int32_t *day) {
    return eutime_day_from_text(core_str_from_cstr(date), day);
}

int64_t mocase_local_utc(const mocase_date_time *when) {
    int32_t day = 0;
    if (!mocase_day_of(when->date, &day)) {
        return 0;
    }
    return eutime_local_to_utc(day, when->hour * SECONDS_PER_HOUR + when->minute * SECONDS_PER_MINUTE, CLUB_UTC_OFFSET_S);
}

int64_t mocase_night_start(int32_t day) {
    return eutime_night_start_utc(day, CLUB_UTC_OFFSET_S);
}

mocase_kind mocase_kind_of(const ev_type_t *rows, size_t count, uint16_t type) {
    mocase_kind kind = {rows, count, type};
    return kind;
}

bool mocase_put_row(const mocase_sink *sink, const mocase_kind *kind, const void *payload, size_t size) {
    for (size_t index = 0; index < kind->count; index++) {
        if (kind->rows[index].id == kind->type) {
            return sink->put(sink->context, &kind->rows[index], payload, size);
        }
    }
    return false;
}

static bool put_name(const mocase_sink *sink, const cal_event_core_t *core, const char *name) {
    cal_event_text_t named;
    size_t length = strlen(name);
    if (length == 0) {
        return true;
    }
    memset(&named, 0, sizeof named);
    memcpy(named.id, core->id, sizeof named.id);
    memcpy(named.text, name, length < sizeof named.text ? length : sizeof named.text);
    mocase_kind kind = mocase_kind_of(cal_types, cal_n_types, CAL_EVENT_NAMED);
    return mocase_put_row(sink, &kind, &named, sizeof named);
}

bool mocase_put_event(const mocase_sink *sink, const mocase_event_spec *spec) {
    cal_event_core_t core;
    mocase_kind kind = mocase_kind_of(cal_types, cal_n_types, CAL_EVENT_SET);
    memset(&core, 0, sizeof core);
    if (!club_id_from_uuid_text(core.id, spec->uuid, strlen(spec->uuid))) {
        return false;
    }
    core.start_utc = eutime_local_to_utc(spec->day, spec->hour * SECONDS_PER_HOUR, CLUB_UTC_OFFSET_S);
    core.end_utc = core.start_utc + (int64_t)spec->hours * SECONDS_PER_HOUR;
    core.brand = BRAND;
    core.status = spec->status;
    core.kind = KIND;
    return mocase_put_row(sink, &kind, &core, sizeof core) && put_name(sink, &core, spec->name);
}

bool mocase_walk(const mocase_sink *sink, mocase_facts_kind kind) {
    if (kind == MOCASE_FACTS_CROWD) {
        return mocase_walk_crowd(sink);
    }
    return mocase_walk_notices(sink) && mocase_walk_week(sink) && mocase_walk_mark(sink, kind);
}
