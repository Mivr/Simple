#include "tools/parity/cases/monthend/mecase_facts.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"
#include "tools/parity/cases/monthend/mecase_story.h"

enum { FIRST_CORR = 900000, MILLISECONDS = 1000 };

typedef struct appender {
    dlog_t log;
    uint32_t next_corr;
} appender;

static const ev_type_t *row_in(const ev_type_t *rows, size_t count, uint16_t type) {
    for (size_t index = 0; index < count; index++) {
        if (rows[index].id == type) {
            return &rows[index];
        }
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *row = row_in(ledger_types, ledger_n_types, type);
    return row != NULL ? row : row_in(sales_types, sales_n_types, type);
}

static bool night_of(const char *date, int32_t *night) {
    return eutime_day_from_text(core_str_from_cstr(date), night);
}

static bool utc_of(const mecase_story_when *when, int64_t *utc) {
    int32_t night = 0;
    if (!night_of(when->night, &night)) {
        return false;
    }
    *utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + when->seconds;
    return true;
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

static bool append_note(appender *target, uint32_t owner, uint8_t field, const char *note) {
    core_str_t text = core_str_from_cstr(note);
    size_t count = textparts_count(text);
    for (size_t index = 0; index < count; index++) {
        textparts_part_t part;
        memset(&part, 0, sizeof part);
        if (!textparts_make(text, index, &part)) {
            return false;
        }
        club_id_from_u32(part.owner, owner);
        part.field = field;
        if (!append_event(target, LEDGER_TEXT_SET, &part, sizeof part)) {
            return false;
        }
    }
    return true;
}

static bool fill_entry(ledger_entry_t *payload, uint32_t number, const mecase_story_entry *row) {
    memset(payload, 0, sizeof *payload);
    payload->entry = number;
    payload->amount_cents = row->amount_cents;
    payload->recorded_by = row->person;
    payload->import_key = row->import_key;
    payload->direction = row->direction;
    payload->kind = row->kind;
    payload->category = row->category;
    payload->till = row->till;
    payload->flags = row->flags;
    payload->note_len = (uint16_t)strlen(row->note);
    memcpy(payload->counterparty, row->counterparty, strlen(row->counterparty));
    return night_of(row->when.night, &payload->night) && utc_of(&row->when, &payload->recorded_utc);
}

static bool append_entry(appender *target, uint32_t number, const mecase_story_entry *row) {
    ledger_entry_t payload;
    bool appended = fill_entry(&payload, number, row) && append_event(target, LEDGER_ENTRY_ADDED, &payload, sizeof payload) &&
                    append_note(target, number, LEDGER_TEXT_ENTRY_NOTE, row->note);
    target->next_corr++;
    return appended;
}

static bool fill_count(ledger_count_t *payload, uint32_t number, const mecase_story_count *row) {
    memset(payload, 0, sizeof *payload);
    payload->count = number;
    payload->counted_cents = row->counted_cents;
    payload->recorded_by = row->person;
    payload->book_cents = row->book_cents;
    payload->import_key = row->import_key;
    payload->correction_entry = row->correction_entry;
    payload->coins_cents = row->coins_cents;
    memcpy(payload->pieces, row->pieces, sizeof payload->pieces);
    payload->flags = row->flags;
    payload->note_len = (uint16_t)strlen(row->note);
    return night_of(row->when.night, &payload->night) && utc_of(&row->when, &payload->counted_utc);
}

static bool append_count(appender *target, uint32_t number, const mecase_story_count *row) {
    ledger_count_t payload;
    bool appended = fill_count(&payload, number, row) && append_event(target, LEDGER_COUNT_RECORDED, &payload, sizeof payload) &&
                    append_note(target, number, LEDGER_TEXT_COUNT_NOTE, row->note);
    target->next_corr++;
    return appended;
}

static bool append_void(appender *target, const mecase_story_void *row) {
    ledger_void_t payload;
    bool appended;
    memset(&payload, 0, sizeof payload);
    payload.entry = row->entry;
    payload.voided_by = row->person;
    payload.number = row->number;
    payload.reason_len = (uint8_t)strlen(row->reason);
    memcpy(payload.reason, row->reason, strlen(row->reason));
    appended = utc_of(&row->when, &payload.voided_utc) && append_event(target, LEDGER_ENTRY_VOIDED, &payload, sizeof payload);
    target->next_corr++;
    return appended;
}

static bool append_receipt(appender *target, const mecase_story_receipt *row) {
    sales_receipt_t payload;
    bool appended;
    memset(&payload, 0, sizeof payload);
    payload.receipt = row->number;
    payload.cash_cents = row->cash_cents;
    payload.card_cents = row->card_cents;
    payload.other_cents = row->other_cents;
    payload.tip_cents = row->tip_cents;
    payload.reg = row->reg;
    payload.status = row->status;
    payload.kind = row->kind;
    appended = night_of(row->when.night, &payload.night);
    if (appended && row->status != SALES_STATUS_OPEN) {
        appended = utc_of(&row->when, &payload.complete_utc);
    }
    appended = appended && append_event(target, SALES_RECEIPT_SET, &payload, sizeof payload);
    target->next_corr++;
    return appended;
}

static bool append_totals(appender *target, const mecase_story_totals *row) {
    sales_night_totals_t payload;
    bool appended;
    memset(&payload, 0, sizeof payload);
    payload.bar_cents = row->bar_cents;
    payload.door_cents = row->door_cents;
    appended = night_of(row->night, &payload.night) && append_event(target, SALES_NIGHT_TOTALS_SET, &payload, sizeof payload);
    target->next_corr++;
    return appended;
}

static bool append_taken(appender *target) {
    sales_taken_up_to_t payload;
    mecase_story_when when = {mecase_story_taken_night, mecase_story_taken_seconds};
    bool appended = utc_of(&when, &payload.up_to_utc) && append_event(target, SALES_TAKEN_UP_TO, &payload, sizeof payload);
    target->next_corr++;
    return appended;
}

static bool append_ledger(appender *target) {
    for (size_t index = 0; index < mecase_story_entry_count; index++) {
        if (!append_entry(target, (uint32_t)index + 1u, &mecase_story_entries[index])) {
            return false;
        }
    }
    for (size_t index = 0; index < mecase_story_count_count; index++) {
        if (!append_count(target, (uint32_t)index + 1u, &mecase_story_counts[index])) {
            return false;
        }
    }
    for (size_t index = 0; index < mecase_story_void_count; index++) {
        if (!append_void(target, &mecase_story_voids[index])) {
            return false;
        }
    }
    return true;
}

static bool append_sales(appender *target) {
    for (size_t index = 0; index < mecase_story_receipt_count; index++) {
        if (!append_receipt(target, &mecase_story_receipts[index])) {
            return false;
        }
    }
    for (size_t index = 0; index < mecase_story_night_totals_count; index++) {
        if (!append_totals(target, &mecase_story_night_totals[index])) {
            return false;
        }
    }
    return append_taken(target);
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

bool mecase_facts_append(ports_kfs_t files, core_str_t name) {
    static appender target;
    return open_log(&target, files, name) && append_sales(&target) && append_ledger(&target);
}

static size_t note_parts(const char *note) {
    return textparts_count(core_str_from_cstr(note));
}

size_t mecase_facts_count(void) {
    size_t count = mecase_story_receipt_count + mecase_story_night_totals_count + 1u + mecase_story_void_count;
    for (size_t index = 0; index < mecase_story_entry_count; index++) {
        count += 1u + note_parts(mecase_story_entries[index].note);
    }
    for (size_t index = 0; index < mecase_story_count_count; index++) {
        count += 1u + note_parts(mecase_story_counts[index].note);
    }
    return count;
}
