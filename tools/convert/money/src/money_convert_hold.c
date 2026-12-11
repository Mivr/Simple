#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/src/money_convert_internal.h"

typedef struct hold_family {
    uint16_t text_kind;
    uint16_t rejected_kind;
    uint8_t field;
} hold_family;

static hold_family family_of(money_convert_held held) {
    hold_family family = {OLD_LEDGER_TEXT_SET, OLD_LEDGER_REJECTED, OLD_LEDGER_TEXT_ENTRY_NOTE};
    if (held == MONEY_CONVERT_HELD_COUNT) family.field = OLD_LEDGER_TEXT_COUNT_NOTE;
    if (held != MONEY_CONVERT_HELD_REQUEST) return family;
    family.text_kind = OLD_PAYREQ_REASON_SET;
    family.rejected_kind = OLD_PAYREQ_REJECTED;
    family.field = OLD_PAYREQ_FIELD_REASON;
    return family;
}

static const money_convert_stage *stage_of(const money_convert *money) {
    return money->hold.held == MONEY_CONVERT_HELD_REQUEST ? &money->reason : &money->note;
}

static uint32_t held_owner(const money_convert *money) {
    uint32_t owner = 0;
    memcpy(&owner, money->hold.record, sizeof owner);
    return owner;
}

static bool keeps_correction(const money_convert *money, const convert_old *record) {
    old_ledger_count_t count;
    old_ledger_entry_t entry;
    if (money->hold.held != MONEY_CONVERT_HELD_COUNT || money->hold.corrected || record->type != OLD_LEDGER_ENTRY_ADDED) return false;
    memcpy(&count, money->hold.record, sizeof count);
    memcpy(&entry, record->payload, sizeof entry);
    if (count.correction_entry == 0 || entry.entry != count.correction_entry || entry.note_len != 0) return false;
    return entry.kind == OLD_LEDGER_KIND_CORRECTION && (entry.flags & OLD_LEDGER_FLAG_FROM_COUNT) != 0;
}

bool money_convert_keeps(const money_convert *money, const convert_old *record) {
    hold_family family = family_of(money->hold.held);
    textparts_part_t part;
    uint32_t owner = 0;
    if (keeps_correction(money, record)) return true;
    if (money->hold.held == MONEY_CONVERT_HELD_NONE) return false;
    if (record->type == family.rejected_kind) return money->hold.queued < MONEY_CONVERT_QUEUE;
    if (record->type != family.text_kind || !money_convert_part_of(record, &part, &owner)) return false;
    return owner == held_owner(money) && money_convert_stage_owns(stage_of(money), owner, part.field) && part.field == family.field;
}

void money_convert_keep_held(money_convert *money, const convert_old *record, money_convert_held held) {
    money->hold.held = held;
    money->hold.queued = 0;
    memcpy(money->hold.record, record->payload, sizeof money->hold.record);
}

convert_rc money_convert_take(money_convert *money, const convert_old *record, convert *frame) {
    textparts_part_t part;
    uint32_t owner = 0;
    if (record->type == OLD_LEDGER_ENTRY_ADDED) {
        money->hold.correction = *record;
        money->hold.corrected = true;
        return CONVERT_OK;
    }
    if (record->type == family_of(money->hold.held).rejected_kind) {
        money->hold.queue[money->hold.queued++] = *record;
        return CONVERT_OK;
    }
    (void)money_convert_part_of(record, &part, &owner);
    if (money->hold.held == MONEY_CONVERT_HELD_REQUEST) {
        return money_convert_stage_apply(&money->reason, &part, frame, BANK_PAYREQ_ADDED);
    }
    return money_convert_ledger(money, record, frame);
}

static convert_rc write_held(money_convert *money, convert *frame) {
    if (money->hold.held == MONEY_CONVERT_HELD_ENTRY) return money_convert_write_entry(money, frame);
    if (money->hold.held == MONEY_CONVERT_HELD_COUNT) return money_convert_write_count(money, frame);
    return money_convert_write_request(money, frame);
}

static convert_rc write_correction(money_convert *money, convert *frame) {
    money->hold.corrected = false;
    memcpy(money->hold.record, money->hold.correction.payload, sizeof money->hold.record);
    money->hold.held = MONEY_CONVERT_HELD_ENTRY;
    return money_convert_write_entry(money, frame);
}

convert_rc money_convert_flush(money_convert *money, convert *frame) {
    convert_rc result;
    if (money->hold.held == MONEY_CONVERT_HELD_NONE) return CONVERT_OK;
    result = write_held(money, frame);
    if (result == CONVERT_OK && money->hold.corrected) result = write_correction(money, frame);
    money->hold.held = MONEY_CONVERT_HELD_NONE;
    money->hold.corrected = false;
    for (uint32_t index = 0; index < money->hold.queued && result == CONVERT_OK; index++) {
        result = money_convert_rejected(money, &money->hold.queue[index], frame);
    }
    money->hold.queued = 0;
    return result;
}
