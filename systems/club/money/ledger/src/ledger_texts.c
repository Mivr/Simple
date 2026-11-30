#include "systems/club/money/ledger/ledger.h"

static core_str_t ledger_no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

core_str_t ledger_counterparty(const ledger_texts_t *texts, uint32_t entry) {
    (void)texts;
    (void)entry;
    return ledger_no_text();
}

core_str_t ledger_note(const ledger_texts_t *texts, uint32_t entry) {
    (void)texts;
    (void)entry;
    return ledger_no_text();
}

bool ledger_note_complete(const ledger_texts_t *texts, uint32_t entry) {
    (void)texts;
    (void)entry;
    return false;
}

core_str_t ledger_count_note(const ledger_texts_t *texts, uint32_t count) {
    (void)texts;
    (void)count;
    return ledger_no_text();
}

bool ledger_count_note_complete(const ledger_texts_t *texts, uint32_t count) {
    (void)texts;
    (void)count;
    return false;
}

core_str_t ledger_void_reason(const ledger_slice_t *ledger, const ledger_texts_t *texts, uint32_t entry) {
    (void)ledger;
    (void)texts;
    (void)entry;
    return ledger_no_text();
}

bool ledger_space(const ledger_slice_t *ledger, const ledger_texts_t *texts, ledger_space_t *out) {
    (void)ledger;
    (void)texts;
    (void)out;
    return false;
}
