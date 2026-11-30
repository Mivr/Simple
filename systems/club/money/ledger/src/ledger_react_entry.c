#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

static uint8_t replaces_problem(const ledger_slice_t *ledger, uint32_t replaces) {
    const ledger_void_record_t *voided;
    if (replaces == 0) return LEDGER_VALID;
    if (ledger_entry(ledger, replaces) == NULL) return LEDGER_REJECT_UNKNOWN;
    voided = ledger_void(ledger, replaces);
    if (voided == NULL) return LEDGER_REJECT_NOT_VOIDED;
    return voided->replaced_by != 0 ? LEDGER_REJECT_ALREADY_REPLACED : LEDGER_VALID;
}

static uint8_t placement_problem(const ledger_slice_t *ledger, const ledger_entry_t *entry) {
    if (entry->kind == LEDGER_KIND_OPENING && ledger->n_entries + ledger->n_counts > 0) {
        return LEDGER_REJECT_NOT_EMPTY;
    }
    if ((entry->flags & LEDGER_FLAG_BEFORE_COUNT) != 0) return LEDGER_VALID;
    if (ledger_count_follows(ledger, ledger_entry_position(ledger, entry))) return LEDGER_REJECT_BEFORE_COUNT;
    return LEDGER_VALID;
}

static uint8_t room_problem(const ledger_ctx_t *ctx, const ledger_entry_t *entry) {
    size_t counterparty_len = ledger_text_len(entry->counterparty, LEDGER_COUNTERPARTY_MAX);
    if (ctx->ledger->n_entries >= LEDGER_ENTRIES_CAP) return LEDGER_REJECT_FULL;
    if (ledger_text_free(ctx->texts) < counterparty_len + entry->note_len) return LEDGER_REJECT_TEXTS_FULL;
    return LEDGER_VALID;
}

static uint8_t add_refusal(const ledger_ctx_t *ctx, const ledger_entry_t *entry) {
    uint8_t problem = ledger_entry_problem(entry, false);
    if (problem == LEDGER_VALID) problem = replaces_problem(ctx->ledger, entry->replaces);
    if (problem == LEDGER_VALID) problem = placement_problem(ctx->ledger, entry);
    if (problem == LEDGER_VALID) problem = room_problem(ctx, entry);
    return problem;
}

static void emit_added(const ledger_ctx_t *ctx, ledger_entry_t entry) {
    entry.entry = ctx->ledger->n_entries + 1u;
    ledger_emit(ctx, LEDGER_ENTRY_ADDED, &entry, sizeof entry);
}

void ledger_react_add_entry(const ledger_ctx_t *ctx) {
    ledger_entry_t entry;
    uint8_t problem;
    if (!ev_get(ctx->command, ledger_row(LEDGER_ADD_ENTRY), &entry, sizeof entry)) return;
    problem = add_refusal(ctx, &entry);
    if (problem != LEDGER_VALID) {
        ledger_reject(ctx, ledger_rejection(entry.replaces, entry.night, entry.import_key), problem);
        return;
    }
    emit_added(ctx, entry);
}

static bool same_counterparty(const ledger_texts_t *texts, uint32_t record_id, const ledger_entry_t *entry) {
    core_str_t stored = ledger_counterparty(texts, record_id);
    size_t len = ledger_text_len(entry->counterparty, LEDGER_COUNTERPARTY_MAX);
    return stored.len == len && (len == 0 || memcmp(stored.ptr, entry->counterparty, len) == 0);
}

static bool same_import(const ledger_ctx_t *ctx, uint32_t record_id, const ledger_entry_t *entry) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, record_id);
    const ledger_text_ref_t *ref = ledger_entry_ref(ctx->texts, record_id);
    uint16_t note_len = ref == NULL ? 0 : ref->note_len;
    if (record->night != entry->night || record->amount_cents != entry->amount_cents) return false;
    if (record->direction != entry->direction || record->kind != entry->kind) return false;
    if (record->category != entry->category || record->till != entry->till) return false;
    if ((record->flags & LEDGER_FLAG_PROVISIONAL) != (entry->flags & LEDGER_FLAG_PROVISIONAL)) return false;
    return note_len == entry->note_len && same_counterparty(ctx->texts, record_id, entry);
}

static uint8_t import_refusal(const ledger_ctx_t *ctx, const ledger_entry_t *entry) {
    uint8_t problem = ledger_entry_problem(entry, true);
    uint32_t existing;
    if (problem != LEDGER_VALID) return problem;
    existing = ledger_imported_entry(ctx->ledger, entry->night, entry->import_key);
    if (existing != 0) return same_import(ctx, existing, entry) ? LEDGER_SAME : LEDGER_REJECT_IMPORT_CHANGED;
    problem = placement_problem(ctx->ledger, entry);
    return problem == LEDGER_VALID ? room_problem(ctx, entry) : problem;
}

void ledger_react_imported_entry(const ledger_ctx_t *ctx) {
    ledger_entry_t entry;
    uint8_t problem;
    if (!ev_get(ctx->command, ledger_row(LEDGER_PUT_IMPORTED_ENTRY), &entry, sizeof entry)) return;
    problem = import_refusal(ctx, &entry);
    if (problem == LEDGER_SAME) return;
    if (problem != LEDGER_VALID) {
        ledger_reject(ctx, ledger_rejection(0, entry.night, entry.import_key), problem);
        return;
    }
    entry.flags = (uint8_t)(LEDGER_FLAG_IMPORTED | (entry.flags & LEDGER_FLAG_PROVISIONAL));
    emit_added(ctx, entry);
}
