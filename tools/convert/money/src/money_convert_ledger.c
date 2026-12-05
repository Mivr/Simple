#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/src/money_convert_internal.h"

static const char COUNTERPARTY[] = "counterparty";
static const char RESERVED[] = "reserved";
static const char NOTE_LEN[] = "note_len";
static const char REASON[] = "reason";
static const char TEXT_DONE[] = "text_done";
static const char NO_RECORD[] = "text_without_record";

static uint16_t text_length(const char *text, uint16_t capacity) {
    uint16_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return length;
}

static uint16_t note_bytes(const money_convert *money, uint32_t owner, uint8_t field, uint16_t declared) {
    const money_convert_stage *stage = &money->note;
    if (declared == 0 || !money_convert_stage_owns(stage, owner, field) || !money_convert_stage_complete(stage)) return 0;
    return stage->state.len == declared ? declared : 0;
}

static money_ledger_entry_added entry_event(const old_ledger_entry_t *old, uint16_t counterparty, uint16_t note) {
    money_ledger_entry_added event;
    memset(&event, 0, sizeof event);
    memcpy(&event, old, offsetof(old_ledger_entry_t, recorded_utc));
    event.import_key = old->import_key;
    event.replaces = old->replaces;
    event.direction = old->direction;
    event.kind = old->kind;
    event.category = old->category;
    event.till = old->till;
    event.counterparty_bytes = counterparty;
    event.note_bytes = note;
    event.flags = old->flags;
    event.text_missing = old->note_len != note ? 1 : 0;
    return event;
}

static bool ends_in_zeros(const char *text, uint32_t size, uint32_t used) {
    return used <= size && money_convert_zero((const unsigned char *)text + used, size - used);
}

convert_rc money_convert_write_entry(money_convert *money, convert *frame) {
    old_ledger_entry_t old;
    money_ledger_entry_added event;
    money_convert_out out = {MONEY_LEDGER_ENTRY_ADDED, sizeof event, CONVERT_TIME_WHEN, 0, 0};
    uint16_t counterparty;
    uint16_t note;
    memcpy(&old, money->hold.record, sizeof old);
    counterparty = text_length(old.counterparty, sizeof old.counterparty);
    if (!ends_in_zeros(old.counterparty, sizeof old.counterparty, counterparty)) return money_convert_stop(frame, out.kind, COUNTERPARTY, counterparty);
    if (old.reserved != 0) return money_convert_stop(frame, out.kind, RESERVED, old.reserved);
    note = note_bytes(money, old.entry, OLD_LEDGER_TEXT_ENTRY_NOTE, old.note_len);
    event = entry_event(&old, counterparty, note);
    memcpy(money->payload, &event, sizeof event);
    memcpy(money->payload + sizeof event, old.counterparty, counterparty);
    memcpy(money->payload + sizeof event + counterparty, money->note.text, note);
    out.bytes = (uint32_t)(sizeof event + counterparty + note);
    out.when = old.recorded_utc;
    out.text_bytes = (uint32_t)(counterparty + note);
    return money_convert_emit(money, frame, &out);
}

static money_ledger_count_recorded count_event(const old_ledger_count_t *old, uint16_t note) {
    money_ledger_count_recorded event;
    memset(&event, 0, sizeof event);
    memcpy(&event, old, offsetof(old_ledger_count_t, counted_utc));
    event.book_cents = old->book_cents;
    event.import_key = old->import_key;
    event.correction_entry = old->correction_entry;
    event.coins_cents = old->coins_cents;
    memcpy(event.pieces, old->pieces, sizeof event.pieces);
    event.note_bytes = note;
    event.flags = old->flags;
    event.text_missing = old->note_len != note ? 1 : 0;
    return event;
}

convert_rc money_convert_write_count(money_convert *money, convert *frame) {
    old_ledger_count_t old;
    money_ledger_count_recorded event;
    money_convert_out out = {MONEY_LEDGER_COUNT_RECORDED, sizeof event, CONVERT_TIME_WHEN, 0, 0};
    uint16_t note;
    memcpy(&old, money->hold.record, sizeof old);
    if (old.reserved != 0 || !money_convert_zero(old.reserved2, sizeof old.reserved2)) {
        return money_convert_stop(frame, out.kind, RESERVED, old.reserved);
    }
    note = note_bytes(money, old.count, OLD_LEDGER_TEXT_COUNT_NOTE, old.note_len);
    event = count_event(&old, note);
    memcpy(money->payload, &event, sizeof event);
    memcpy(money->payload + sizeof event, money->note.text, note);
    out.bytes = (uint32_t)(sizeof event + note);
    out.when = old.counted_utc;
    out.text_bytes = note;
    return money_convert_emit(money, frame, &out);
}

static convert_rc write_void(money_convert *money, const convert_old *record, convert *frame) {
    old_ledger_void_t old;
    money_ledger_entry_voided event;
    money_convert_out out = {MONEY_LEDGER_ENTRY_VOIDED, sizeof event, CONVERT_TIME_WHEN, 0, 0};
    memcpy(&old, record->payload, sizeof old);
    if (!ends_in_zeros(old.reason, sizeof old.reason, old.reason_len)) return money_convert_stop(frame, out.kind, REASON, old.reason_len);
    memset(&event, 0, sizeof event);
    event.entry = old.entry;
    event.voided_by = old.voided_by;
    event.number = old.number;
    event.flags = old.flags;
    event.reason_bytes = old.reason_len;
    memcpy(money->payload, &event, sizeof event);
    memcpy(money->payload + sizeof event, old.reason, old.reason_len);
    out.bytes = (uint32_t)(sizeof event + old.reason_len);
    out.when = old.voided_utc;
    out.text_bytes = old.reason_len;
    return money_convert_emit(money, frame, &out);
}

static bool part_matches(const money_convert_stage *stage, const textparts_part_t *part) {
    textparts_part_t made;
    core_str_t text = {stage->text, stage->state.len};
    if (!textparts_make(text, part->part, &made)) return false;
    return made.n_parts == part->n_parts && made.len == part->len && memcmp(made.text, part->text, made.len) == 0;
}

static convert_rc apply_part(money_convert *money, const convert_old *record, convert *frame) {
    textparts_part_t part;
    uint32_t owner = 0;
    uint16_t kind = money->hold.held == MONEY_CONVERT_HELD_COUNT ? MONEY_LEDGER_COUNT_RECORDED : MONEY_LEDGER_ENTRY_ADDED;
    bool held = money->hold.held != MONEY_CONVERT_HELD_NONE && money->hold.held != MONEY_CONVERT_HELD_REQUEST;
    if (!money_convert_part_of(record, &part, &owner) || !money_convert_stage_owns(&money->note, owner, part.field)) {
        return money_convert_stop(frame, kind, NO_RECORD, owner);
    }
    if (money_convert_stage_complete(&money->note) && money->note.state.len == money->note.capacity) {
        return part_matches(&money->note, &part) ? CONVERT_OK : money_convert_stop(frame, kind, TEXT_DONE, part.part);
    }
    if (!held) return money_convert_stage_repeats(&money->note, &part) ? CONVERT_OK : money_convert_stop(frame, kind, NO_RECORD, owner);
    return money_convert_stage_apply(&money->note, &part, frame, kind);
}

static convert_rc hold_noted(money_convert *money, const convert_old *record, money_convert_held held, convert *frame) {
    uint32_t owner = 0;
    uint16_t declared = 0;
    bool count = held == MONEY_CONVERT_HELD_COUNT;
    memcpy(&owner, record->payload, sizeof owner);
    memcpy(&declared, record->payload + (count ? offsetof(old_ledger_count_t, note_len) : offsetof(old_ledger_entry_t, note_len)),
           sizeof declared);
    if (declared > MONEY_NOTE_MAX) {
        return money_convert_stop(frame, count ? MONEY_LEDGER_COUNT_RECORDED : MONEY_LEDGER_ENTRY_ADDED, NOTE_LEN, declared);
    }
    money_convert_keep_held(money, record, held);
    money->note.open = 0;
    if (declared > 0) {
        money_convert_stage_open(&money->note, owner, count ? OLD_LEDGER_TEXT_COUNT_NOTE : OLD_LEDGER_TEXT_ENTRY_NOTE, declared);
    }
    return CONVERT_OK;
}

convert_rc money_convert_ledger(money_convert *money, const convert_old *record, convert *frame) {
    if (record->type == OLD_LEDGER_ENTRY_ADDED) return hold_noted(money, record, MONEY_CONVERT_HELD_ENTRY, frame);
    if (record->type == OLD_LEDGER_COUNT_RECORDED) return hold_noted(money, record, MONEY_CONVERT_HELD_COUNT, frame);
    if (record->type == OLD_LEDGER_ENTRY_VOIDED) return write_void(money, record, frame);
    return apply_part(money, record, frame);
}
