#include "tools/parity/cases/notifications/ntcase_facts.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/notify/alerts/alerts.h"
#include "tools/parity/cases/notifications/ntcase_story.h"

enum { FIRST_CORR = 900000, SECONDS_PER_HOUR = 3600, SECONDS_PER_MINUTE = 60, MILLISECONDS = 1000, BYTE_BITS = 8, MANY_FIRST_NUMBER = 1000 };

typedef struct appender {
    dlog_t log;
    uint32_t next_corr;
} appender;

static const ev_type_t *row_of(uint16_t type) {
    for (size_t index = 0; index < notify_n_types; index++) {
        if (notify_types[index].id == type) {
            return &notify_types[index];
        }
    }
    return NULL;
}

static bool day_of(const char *date, int32_t *day) {
    return eutime_day_from_text(core_str_from_cstr(date), day);
}

static bool utc_of(const ntcase_story_time *time, int64_t *utc) {
    int32_t day = 0;
    if (time->date == NULL) {
        *utc = time->utc;
        return true;
    }
    if (!day_of(time->date, &day)) {
        return false;
    }
    *utc = eutime_local_to_utc(day, time->hour * SECONDS_PER_HOUR + time->minute * SECONDS_PER_MINUTE, CLUB_UTC_OFFSET_S);
    return true;
}

static bool put_number(uint8_t *subject, const ntcase_story_put *put) {
    int32_t day = 0;
    uint32_t number = put->number;
    if (put->width == 0) {
        return true;
    }
    if (put->date != NULL) {
        if (!day_of(put->date, &day)) {
            return false;
        }
        number = (uint32_t)day;
    }
    for (uint8_t index = 0; index < put->width; index++) {
        subject[put->offset + index] = (uint8_t)(number >> (BYTE_BITS * index));
    }
    return true;
}

static bool fill_opened(notify_opened_t *opened, const ntcase_story_opened *row) {
    int32_t night = 0;
    memset(opened, 0, sizeof *opened);
    for (size_t index = 0; index < NTCASE_STORY_PUTS; index++) {
        if (!put_number(opened->subject, &row->puts[index])) {
            return false;
        }
    }
    if (row->night != NULL && !day_of(row->night, &night)) {
        return false;
    }
    opened->night = night;
    opened->kind = row->kind;
    opened->amount_cents = row->amount_cents;
    memcpy(opened->title, row->title, strlen(row->title));
    return utc_of(&row->raised, &opened->raised_utc);
}

static bool append_event(appender *target, uint16_t type, const void *payload, size_t size) {
    ev_t event;
    const ev_type_t *row = row_of(type);
    if (row == NULL || !ev_put(&event, row, payload, size)) {
        return false;
    }
    event.h.seq = dlog_next_seq(&target->log);
    event.h.corr = target->next_corr;
    event.h.mono_ms = (uint64_t)target->next_corr * MILLISECONDS;
    return dlog_append(&target->log, &event) == DLOG_OK;
}

static bool append_opened(appender *target, const ntcase_story_opened *row) {
    notify_opened_t opened;
    bool appended = fill_opened(&opened, row) && append_event(target, NOTIFY_OPENED, &opened, sizeof opened);
    target->next_corr++;
    return appended;
}

static bool append_note(appender *target, uint32_t notification, const char *note) {
    core_str_t text = core_str_from_cstr(note);
    size_t count = textparts_count(text);
    for (size_t index = 0; index < count; index++) {
        textparts_part_t part;
        memset(&part, 0, sizeof part);
        if (!textparts_make(text, index, &part)) {
            return false;
        }
        club_id_from_u32(part.owner, notification);
        part.field = NOTIFY_FIELD_NOTE;
        if (!append_event(target, NOTIFY_NOTE_SET, &part, sizeof part)) {
            return false;
        }
    }
    return true;
}

static bool append_done(appender *target, const ntcase_story_done *row) {
    notify_done_t done;
    size_t length = row->note == NULL ? 0 : strlen(row->note);
    bool appended;
    memset(&done, 0, sizeof done);
    done.id = row->notification;
    done.person = row->person;
    done.note_len = row->announced != 0 ? row->announced : (uint16_t)length;
    if (!utc_of(&row->done, &done.done_utc) || !append_event(target, NOTIFY_DONE, &done, sizeof done)) {
        return false;
    }
    appended = row->note == NULL || append_note(target, row->notification, row->note);
    target->next_corr++;
    return appended;
}

static bool append_story(appender *target) {
    for (size_t index = 0; index < ntcase_story_opened_count; index++) {
        if (!append_opened(target, &ntcase_story_opened_rows[index])) {
            return false;
        }
    }
    for (size_t index = 0; index < ntcase_story_done_count; index++) {
        if (!append_done(target, &ntcase_story_done_rows[index])) {
            return false;
        }
    }
    return true;
}

static bool append_many(appender *target) {
    ntcase_story_opened row = {NOTIFY_KIND_INVOICE_UNPAID, {{0, 4, 0, NULL}}, NULL, 0, {"2026-11-20", 8, 0, 0}, "Invoice not paid"};
    for (uint32_t index = 0; index < NTCASE_MANY_OPENED; index++) {
        row.puts[0].number = MANY_FIRST_NUMBER + index;
        row.amount_cents = (int64_t)index * 100 + 5;
        if (!append_opened(target, &row)) {
            return false;
        }
    }
    return true;
}

static bool keep_all(void *context, const ev_t *event) {
    (void)context;
    (void)event;
    return true;
}

static bool open_log(appender *target, ports_kfs_t files, core_str_t name) {
    static _Alignas(8) unsigned char buffer[DLOG_REC_BYTES * 8];
    uint64_t seen = 0;
    uint64_t torn = 0;
    memset(target, 0, sizeof *target);
    target->next_corr = FIRST_CORR;
    return dlog_open(&target->log, files, name, 1, buffer, sizeof buffer, keep_all, NULL, &seen, &torn) == DLOG_OK && torn == 0;
}

bool ntcase_facts_append(ports_kfs_t files, core_str_t name, ntcase_facts_kind kind) {
    static appender target;
    if (kind != NTCASE_FACTS_STORY && kind != NTCASE_FACTS_MANY) {
        return false;
    }
    if (!open_log(&target, files, name)) {
        return false;
    }
    return kind == NTCASE_FACTS_STORY ? append_story(&target) : append_many(&target);
}

size_t ntcase_facts_count(ntcase_facts_kind kind) {
    size_t count = 0;
    if (kind == NTCASE_FACTS_MANY) {
        return NTCASE_MANY_OPENED;
    }
    count = ntcase_story_opened_count + ntcase_story_done_count;
    for (size_t index = 0; index < ntcase_story_done_count; index++) {
        const char *note = ntcase_story_done_rows[index].note;
        count += note == NULL ? 0u : textparts_count(core_str_from_cstr(note));
    }
    return count;
}
