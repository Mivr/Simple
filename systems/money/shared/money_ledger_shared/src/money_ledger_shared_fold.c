#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_glue.h"
#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

static bool entry_fact_ok(const money_ledger_entry_added *event) {
    if (!money_ledger_shared_combination_ok(event->direction, event->kind, event->category, event->till)) return false;
    if (event->night < LEDGER_SHARED_NIGHT_MIN || event->night > LEDGER_SHARED_NIGHT_MAX) return false;
    return event->amount_cents >= 0 && event->amount_cents <= LEDGER_SHARED_ENTRY_MAX_CENTS;
}

static bool count_fact_ok(const money_ledger_count_recorded *event) {
    if (event->night < LEDGER_SHARED_NIGHT_MIN || event->night > LEDGER_SHARED_NIGHT_MAX) return false;
    return event->counted_cents >= 0 && event->counted_cents <= LEDGER_SHARED_COUNT_MAX_CENTS;
}

static bool tail_fits(uint32_t first, uint32_t second, ev_bytes tail) {
    return first <= LEDGER_SHARED_COUNTERPARTY_MAX && second <= LEDGER_SHARED_NOTE_MAX && tail.len == first + second;
}

static void refuse_text(ledger_part *ledger, money_ledger_shared_text *ref) {
    memset(ref, 0, sizeof *ref);
    ref->state = LEDGER_SHARED_TEXT_NOT_HELD;
    money_ledger_shared_count_refused(ledger);
}

static void keep_text(ledger_part *ledger, money_ledger_shared_text *ref, ev_bytes first, ev_bytes second) {
    if (!money_ledger_shared_text_put(ledger, ref, first, second)) refuse_text(ledger, ref);
}

static money_ledger_shared_record record_of(const money_ledger_entry_added *event, int64_t seconds) {
    money_ledger_shared_record record = {.night = event->night, .amount_cents = event->amount_cents,
                                         .recorded_by = event->recorded_by, .import_key = event->import_key,
                                         .recorded_utc = seconds, .direction = event->direction, .kind = event->kind,
                                         .category = event->category, .till = event->till};
    record.flags = (uint8_t)(event->flags & ~LEDGER_SHARED_FLAG_VOIDED);
    return record;
}

static void mark_replaced(ledger_part *ledger, uint32_t replaces, uint32_t entry) {
    uint32_t slot = money_ledger_shared_void_index(ledger, replaces);
    if (replaces == 0 || slot == LEDGER_SHARED_NO_INDEX) return;
    if (ledger->voids[slot].replaced_by == 0) ledger->voids[slot].replaced_by = entry;
}

static void store_entry_text(ledger_part *ledger, const money_ledger_entry_added *event, ev_bytes tail) {
    money_ledger_shared_text *ref = &ledger->entry_text[event->entry - 1u];
    uint32_t first = event->counterparty_bytes;
    uint32_t second = event->note_bytes;
    if (!tail_fits(first, second, tail)) {
        refuse_text(ledger, ref);
        return;
    }
    keep_text(ledger, ref, (ev_bytes){.bytes = tail.bytes, .len = first}, (ev_bytes){.bytes = tail.bytes + first, .len = second});
    if (event->text_missing != 0 && ref->state == LEDGER_SHARED_TEXT_STORED) ref->state = LEDGER_SHARED_TEXT_PARTIAL;
}

void money_ledger_shared_ledger_on_entry_added(ledger_part *ledger, const ev_head *head, const money_ledger_entry_added *event,
                                               ev_bytes tail) {
    uint32_t position;
    if (event->entry <= ledger->n_entries) return;
    if (event->entry != ledger->n_entries + 1u || ledger->n_entries >= LEDGER_SHARED_ENTRIES_CAP || !entry_fact_ok(event)) {
        money_ledger_shared_count_rejected(ledger);
        return;
    }
    position = money_ledger_shared_entry_position(ledger, event->night, event->flags, event->entry);
    money_ledger_shared_order_insert(ledger, position, (uint16_t)ledger->n_entries);
    ledger->entries[ledger->n_entries] = record_of(event, money_ledger_shared_seconds(head));
    ledger->n_entries++;
    mark_replaced(ledger, event->replaces, event->entry);
    store_entry_text(ledger, event, tail);
}

static bool void_applies(const ledger_part *ledger, const money_ledger_entry_voided *event) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(ledger, event->entry);
    if (record == NULL || (record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return false;
    return event->number == ledger->n_voids + 1u && ledger->n_voids < LEDGER_SHARED_VOIDS_CAP;
}

static void store_reason(ledger_part *ledger, uint32_t slot, const money_ledger_entry_voided *event, ev_bytes tail) {
    money_ledger_shared_text *ref = &ledger->void_text[slot];
    uint32_t length = event->reason_bytes;
    bool fits = length >= 1u && length <= LEDGER_SHARED_REASON_MAX && tail.len == length;
    if (!fits) {
        refuse_text(ledger, ref);
        return;
    }
    keep_text(ledger, ref, (ev_bytes){.bytes = NULL, .len = 0}, tail);
}

void money_ledger_shared_ledger_on_entry_voided(ledger_part *ledger, const ev_head *head, const money_ledger_entry_voided *event,
                                                ev_bytes tail) {
    money_ledger_shared_void *record;
    uint32_t slot;
    if (event->number <= ledger->n_voids) return;
    if (!void_applies(ledger, event)) {
        money_ledger_shared_count_rejected(ledger);
        return;
    }
    slot = ledger->n_voids++;
    record = &ledger->voids[slot];
    *record = (money_ledger_shared_void){.entry = event->entry, .voided_by = event->voided_by,
                                         .voided_utc = money_ledger_shared_seconds(head), .flags = event->flags};
    ledger->entries[event->entry - 1u].flags |= LEDGER_SHARED_FLAG_VOIDED;
    store_reason(ledger, slot, event, tail);
}

static money_ledger_shared_count count_record(const money_ledger_count_recorded *event, int64_t seconds) {
    money_ledger_shared_count record = {.count = event->count, .night = event->night, .counted_cents = event->counted_cents,
                                        .recorded_by = event->recorded_by, .counted_utc = seconds,
                                        .book_cents = event->book_cents, .import_key = event->import_key,
                                        .correction_entry = event->correction_entry, .coins_cents = event->coins_cents,
                                        .flags = event->flags, .text_missing = event->text_missing};
    memcpy(record.pieces, event->pieces, sizeof record.pieces);
    return record;
}

static void store_count_text(ledger_part *ledger, uint32_t slot, const money_ledger_count_recorded *event, ev_bytes tail) {
    money_ledger_shared_text *ref = &ledger->count_text[slot];
    ev_bytes none = {.bytes = NULL, .len = 0};
    if (!tail_fits(0, event->note_bytes, tail)) {
        refuse_text(ledger, ref);
        return;
    }
    keep_text(ledger, ref, none, tail);
    if (ref->state != LEDGER_SHARED_TEXT_NOT_HELD) ledger->counts[slot].note_len = ref->note_len;
    if (event->text_missing != 0 && ref->state == LEDGER_SHARED_TEXT_STORED) ref->state = LEDGER_SHARED_TEXT_PARTIAL;
}

void money_ledger_shared_ledger_on_count_recorded(ledger_part *ledger, const ev_head *head,
                                                  const money_ledger_count_recorded *event, ev_bytes tail) {
    uint32_t slot;
    if (event->count <= ledger->n_counts) return;
    if (event->count != ledger->n_counts + 1u || ledger->n_counts >= LEDGER_SHARED_COUNTS_CAP || !count_fact_ok(event)) {
        money_ledger_shared_count_rejected(ledger);
        return;
    }
    slot = ledger->n_counts;
    money_ledger_shared_order_insert(ledger, money_ledger_shared_count_position(ledger, event->night),
                                     (uint16_t)(LEDGER_SHARED_ORDER_COUNT_BASE + slot));
    ledger->counts[slot] = count_record(event, money_ledger_shared_seconds(head));
    ledger->n_counts++;
    store_count_text(ledger, slot, event, tail);
}

void money_ledger_shared_ledger_on_rejected(ledger_part *ledger, const ev_head *head, const money_ledger_rejected *event) {
    (void)head;
    (void)event;
    money_ledger_shared_count_rejected(ledger);
}
