#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

static core_str_t no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

bool money_ledger_shared_text_put(ledger_part *ledger, money_ledger_shared_text *ref, ev_bytes counterparty, ev_bytes note) {
    uint32_t used = money_ledger_shared_clamp(ledger->pool_used, LEDGER_SHARED_TEXT_POOL);
    uint32_t room = LEDGER_SHARED_TEXT_POOL - used;
    uint32_t total = counterparty.len + note.len;
    if (counterparty.len > LEDGER_SHARED_COUNTERPARTY_MAX || note.len > LEDGER_SHARED_NOTE_MAX) return false;
    if (total > room) return false;
    memset(ref, 0, sizeof *ref);
    ref->offset = used;
    ref->counterparty_len = (uint8_t)counterparty.len;
    ref->note_len = (uint16_t)note.len;
    ref->state = LEDGER_SHARED_TEXT_STORED;
    if (counterparty.len > 0) memcpy(&ledger->pool[used], counterparty.bytes, counterparty.len);
    if (note.len > 0) memcpy(&ledger->pool[used + counterparty.len], note.bytes, note.len);
    ledger->pool_used = used + total;
    return true;
}

const money_ledger_shared_text *money_ledger_shared_text_of(const money_ledger_shared_text *table, uint32_t cap, uint32_t number) {
    if (table == NULL || number == 0 || number > cap) return NULL;
    return table[number - 1u].state == LEDGER_SHARED_TEXT_NONE ? NULL : &table[number - 1u];
}

static bool reference_sound(const ledger_part *ledger, const money_ledger_shared_text *ref) {
    uint64_t end = (uint64_t)ref->offset + ref->counterparty_len + ref->note_len;
    return ref->state != LEDGER_SHARED_TEXT_NOT_HELD && end <= LEDGER_SHARED_TEXT_POOL && ledger != NULL;
}

core_str_t money_ledger_shared_text_note(const ledger_part *ledger, const money_ledger_shared_text *ref) {
    if (ref == NULL || ref->state != LEDGER_SHARED_TEXT_STORED || !reference_sound(ledger, ref)) return no_text();
    if (ref->note_len == 0) return no_text();
    return (core_str_t){(const char *)&ledger->pool[ref->offset + ref->counterparty_len], ref->note_len};
}

static const money_ledger_shared_text *entry_text(const ledger_part *ledger, uint32_t entry) {
    if (ledger == NULL || money_ledger_shared_entry(ledger, entry) == NULL) return NULL;
    return money_ledger_shared_text_of(ledger->entry_text, LEDGER_SHARED_ENTRIES_CAP, entry);
}

static const money_ledger_shared_text *count_text(const ledger_part *ledger, uint32_t count) {
    if (ledger == NULL || money_ledger_shared_count_of(ledger, count) == NULL) return NULL;
    return money_ledger_shared_text_of(ledger->count_text, LEDGER_SHARED_COUNTS_CAP, count);
}

core_str_t money_ledger_shared_counterparty(const ledger_part *ledger, uint32_t entry) {
    const money_ledger_shared_text *ref = entry_text(ledger, entry);
    if (ref == NULL || ref->counterparty_len == 0 || !reference_sound(ledger, ref)) return no_text();
    return (core_str_t){(const char *)&ledger->pool[ref->offset], ref->counterparty_len};
}

core_str_t money_ledger_shared_note(const ledger_part *ledger, uint32_t entry) {
    return money_ledger_shared_text_note(ledger, entry_text(ledger, entry));
}

uint16_t money_ledger_shared_note_len(const ledger_part *ledger, uint32_t entry) {
    const money_ledger_shared_text *ref = entry_text(ledger, entry);
    return ref == NULL ? 0 : ref->note_len;
}

bool money_ledger_shared_note_complete(const ledger_part *ledger, uint32_t entry) {
    const money_ledger_shared_text *ref = entry_text(ledger, entry);
    return ref != NULL && ref->state == LEDGER_SHARED_TEXT_STORED && ref->note_len > 0;
}

bool money_ledger_shared_note_missing(const ledger_part *ledger, uint32_t entry) {
    const money_ledger_shared_text *ref = entry_text(ledger, entry);
    return ref != NULL && ref->state >= LEDGER_SHARED_TEXT_PARTIAL;
}

core_str_t money_ledger_shared_count_note(const ledger_part *ledger, uint32_t count) {
    return money_ledger_shared_text_note(ledger, count_text(ledger, count));
}

bool money_ledger_shared_count_note_complete(const ledger_part *ledger, uint32_t count) {
    const money_ledger_shared_text *ref = count_text(ledger, count);
    return ref != NULL && ref->state == LEDGER_SHARED_TEXT_STORED && ref->note_len > 0;
}

bool money_ledger_shared_count_note_missing(const ledger_part *ledger, uint32_t count) {
    const money_ledger_shared_text *ref = count_text(ledger, count);
    return ref != NULL && ref->state >= LEDGER_SHARED_TEXT_PARTIAL;
}

core_str_t money_ledger_shared_void_reason(const ledger_part *ledger, uint32_t entry) {
    const money_ledger_shared_text *ref;
    uint32_t slot;
    if (money_ledger_shared_void_of(ledger, entry) == NULL) return no_text();
    slot = money_ledger_shared_void_index(ledger, entry);
    ref = &ledger->void_text[slot];
    if (ref->state != LEDGER_SHARED_TEXT_STORED || !reference_sound(ledger, ref) || ref->note_len == 0) return no_text();
    return (core_str_t){(const char *)&ledger->pool[ref->offset], ref->note_len};
}
