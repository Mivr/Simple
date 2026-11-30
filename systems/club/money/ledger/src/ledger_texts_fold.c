#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

static void count_refused(ledger_texts_t *texts) {
    if (texts->n_refused < UINT32_MAX) texts->n_refused++;
}

static bool reserve(ledger_texts_t *texts, ledger_text_ref_t *ref, size_t counterparty_len, uint16_t note_len) {
    if (ref->assigned != 0) return true;
    if (note_len > LEDGER_NOTE_MAX || counterparty_len + note_len > ledger_text_free(texts)) return false;
    memset(ref, 0, sizeof *ref);
    ref->at = texts->used;
    ref->note_len = note_len;
    ref->counterparty_len = (uint8_t)counterparty_len;
    ref->assigned = 1;
    texts->used += (uint32_t)(counterparty_len + note_len);
    return true;
}

static void fold_entry(ledger_texts_t *texts, const ev_t *event) {
    ledger_entry_t entry;
    ledger_text_ref_t *ref;
    size_t counterparty_len;
    if (!ev_get(event, ledger_row(LEDGER_ENTRY_ADDED), &entry, sizeof entry)) return;
    if (entry.entry == 0 || entry.entry > LEDGER_ENTRIES_CAP) {
        count_refused(texts);
        return;
    }
    ref = &texts->entries[entry.entry - 1u];
    if (ref->assigned != 0) return;
    counterparty_len = ledger_text_len(entry.counterparty, LEDGER_COUNTERPARTY_MAX);
    if (!reserve(texts, ref, counterparty_len, entry.note_len)) {
        count_refused(texts);
        return;
    }
    memcpy(&texts->pool[ref->at], entry.counterparty, counterparty_len);
}

static void fold_count(ledger_texts_t *texts, const ev_t *event) {
    ledger_count_t count;
    if (!ev_get(event, ledger_row(LEDGER_COUNT_RECORDED), &count, sizeof count)) return;
    if (count.count == 0 || count.count > LEDGER_COUNTS_CAP ||
        !reserve(texts, &texts->counts[count.count - 1u], 0, count.note_len)) {
        count_refused(texts);
    }
}

static void fold_void(ledger_texts_t *texts, const ev_t *event) {
    ledger_void_t voiding;
    ledger_reason_ref_t *ref;
    size_t len;
    if (!ev_get(event, ledger_row(LEDGER_ENTRY_VOIDED), &voiding, sizeof voiding)) return;
    if (voiding.number == 0 || voiding.number > LEDGER_VOIDS_CAP) {
        count_refused(texts);
        return;
    }
    ref = &texts->voids[voiding.number - 1u];
    if (ref->assigned != 0) return;
    len = voiding.reason_len <= LEDGER_REASON_MAX ? voiding.reason_len : 0;
    if (len == 0 || len > ledger_text_free(texts)) {
        count_refused(texts);
        return;
    }
    memcpy(&texts->pool[texts->used], voiding.reason, len);
    ref->at = texts->used;
    ref->len = (uint8_t)len;
    ref->assigned = 1;
    texts->used += (uint32_t)len;
}

static ledger_text_ref_t *part_ref(ledger_texts_t *texts, const textparts_part_t *part) {
    uint32_t number = 0;
    if (!club_id_to_u32(part->owner, &number)) return NULL;
    if (part->field == LEDGER_TEXT_ENTRY_NOTE && number <= LEDGER_ENTRIES_CAP) return &texts->entries[number - 1u];
    if (part->field == LEDGER_TEXT_COUNT_NOTE && number <= LEDGER_COUNTS_CAP) return &texts->counts[number - 1u];
    return NULL;
}

static bool part_already_applied(const ledger_texts_t *texts, const ledger_text_ref_t *ref,
                                 const textparts_part_t *part) {
    const uint8_t *note = &texts->pool[ref->at + ref->counterparty_len];
    const textparts_state_t *state = &ref->state;
    if (state->n_parts != part->n_parts || state->next_part != part->part + 1u || state->len < part->len) {
        return false;
    }
    return memcmp(note + state->len - part->len, part->text, part->len) == 0;
}

static void fold_text(ledger_texts_t *texts, const ev_t *event) {
    textparts_part_t part;
    ledger_text_ref_t *ref;
    char *note;
    if (!ev_get(event, ledger_row(LEDGER_TEXT_SET), &part, sizeof part)) return;
    ref = part_ref(texts, &part);
    if (ref == NULL || ref->assigned == 0 || ref->note_len == 0 || !textparts_part_ok(&part)) {
        count_refused(texts);
        return;
    }
    if (part_already_applied(texts, ref, &part)) return;
    if (ledger_ref_complete(ref)) {
        if (!ledger_part_matches(ledger_ref_note(texts, ref), &part)) count_refused(texts);
        return;
    }
    note = (char *)&texts->pool[ref->at + ref->counterparty_len];
    if (textparts_apply(&ref->state, note, ref->note_len, &part) == TEXTPARTS_REFUSED) count_refused(texts);
}

void ledger_texts_fold(void *slice, const ev_t *event) {
    ledger_texts_t *texts = slice;
    if (texts == NULL || event == NULL) return;
    switch (event->h.type) {
    case LEDGER_ENTRY_ADDED: fold_entry(texts, event); break;
    case LEDGER_COUNT_RECORDED: fold_count(texts, event); break;
    case LEDGER_ENTRY_VOIDED: fold_void(texts, event); break;
    case LEDGER_TEXT_SET: fold_text(texts, event); break;
    default: break;
    }
}
