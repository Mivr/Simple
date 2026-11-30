#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

static core_str_t ledger_no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

const ledger_text_ref_t *ledger_entry_ref(const ledger_texts_t *texts, uint32_t entry) {
    if (texts == NULL || entry == 0 || entry > LEDGER_ENTRIES_CAP) return NULL;
    return texts->entries[entry - 1u].assigned != 0 ? &texts->entries[entry - 1u] : NULL;
}

const ledger_text_ref_t *ledger_count_ref(const ledger_texts_t *texts, uint32_t count) {
    if (texts == NULL || count == 0 || count > LEDGER_COUNTS_CAP) return NULL;
    return texts->counts[count - 1u].assigned != 0 ? &texts->counts[count - 1u] : NULL;
}

bool ledger_ref_complete(const ledger_text_ref_t *ref) {
    if (ref == NULL || ref->note_len == 0) return false;
    return textparts_complete(&ref->state) && ref->state.len == ref->note_len;
}

core_str_t ledger_ref_note(const ledger_texts_t *texts, const ledger_text_ref_t *ref) {
    if (!ledger_ref_complete(ref)) return ledger_no_text();
    return (core_str_t){(const char *)&texts->pool[ref->at + ref->counterparty_len], ref->note_len};
}

bool ledger_part_matches(core_str_t note, const textparts_part_t *part) {
    textparts_part_t made;
    if (!textparts_make(note, part->part, &made)) return false;
    return made.n_parts == part->n_parts && made.len == part->len && memcmp(made.text, part->text, made.len) == 0;
}

uint32_t ledger_text_free(const ledger_texts_t *texts) {
    return texts->used < LEDGER_TEXT_POOL ? LEDGER_TEXT_POOL - texts->used : 0;
}

core_str_t ledger_counterparty(const ledger_texts_t *texts, uint32_t entry) {
    const ledger_text_ref_t *ref = ledger_entry_ref(texts, entry);
    if (ref == NULL || ref->counterparty_len == 0) return ledger_no_text();
    return (core_str_t){(const char *)&texts->pool[ref->at], ref->counterparty_len};
}

core_str_t ledger_note(const ledger_texts_t *texts, uint32_t entry) {
    return ledger_ref_note(texts, ledger_entry_ref(texts, entry));
}

bool ledger_note_complete(const ledger_texts_t *texts, uint32_t entry) {
    return ledger_ref_complete(ledger_entry_ref(texts, entry));
}

core_str_t ledger_count_note(const ledger_texts_t *texts, uint32_t count) {
    return ledger_ref_note(texts, ledger_count_ref(texts, count));
}

bool ledger_count_note_complete(const ledger_texts_t *texts, uint32_t count) {
    return ledger_ref_complete(ledger_count_ref(texts, count));
}

core_str_t ledger_void_reason(const ledger_slice_t *ledger, const ledger_texts_t *texts, uint32_t entry) {
    const ledger_reason_ref_t *ref;
    uint32_t slot;
    if (texts == NULL || ledger_void(ledger, entry) == NULL) return ledger_no_text();
    slot = ledger_void_index(ledger, entry);
    ref = &texts->voids[slot];
    if (ref->assigned == 0 || ref->len == 0) return ledger_no_text();
    return (core_str_t){(const char *)&texts->pool[ref->at], ref->len};
}

bool ledger_space(const ledger_slice_t *ledger, const ledger_texts_t *texts, ledger_space_t *out) {
    if (ledger == NULL || texts == NULL || out == NULL) return false;
    out->entries_free = ledger->n_entries < LEDGER_ENTRIES_CAP ? LEDGER_ENTRIES_CAP - ledger->n_entries : 0;
    out->counts_free = ledger->n_counts < LEDGER_COUNTS_CAP ? LEDGER_COUNTS_CAP - ledger->n_counts : 0;
    out->voids_free = ledger->n_voids < LEDGER_VOIDS_CAP ? LEDGER_VOIDS_CAP - ledger->n_voids : 0;
    out->text_free = ledger_text_free(texts);
    return true;
}
