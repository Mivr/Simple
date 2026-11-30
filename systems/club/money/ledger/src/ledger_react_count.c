#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

static uint8_t void_refusal(const ledger_ctx_t *ctx, const ledger_void_t *voiding) {
    const ledger_slice_t *ledger = ctx->ledger;
    const ledger_record_t *record;
    uint8_t problem = ledger_void_problem(voiding);
    if (problem != LEDGER_VALID) return problem;
    record = ledger_entry(ledger, voiding->entry);
    if (record == NULL) return LEDGER_REJECT_UNKNOWN;
    if ((record->flags & LEDGER_FLAG_VOIDED) != 0) return LEDGER_REJECT_ALREADY_VOIDED;
    if ((voiding->flags & LEDGER_FLAG_BEFORE_COUNT) == 0 &&
        ledger_count_follows(ledger, ledger_line_index(ledger, (uint16_t)(voiding->entry - 1u)) + 1u)) {
        return LEDGER_REJECT_BEFORE_COUNT;
    }
    if (ledger->n_voids >= LEDGER_VOIDS_CAP) return LEDGER_REJECT_FULL;
    if (ledger_text_free(ctx->texts) < voiding->reason_len) return LEDGER_REJECT_TEXTS_FULL;
    return LEDGER_VALID;
}

void ledger_react_void(const ledger_ctx_t *ctx) {
    ledger_void_t voiding;
    uint8_t problem;
    if (!ev_get(ctx->command, ledger_row(LEDGER_VOID_ENTRY), &voiding, sizeof voiding)) return;
    problem = void_refusal(ctx, &voiding);
    if (problem != LEDGER_VALID) {
        ledger_reject(ctx, ledger_rejection(voiding.entry, 0, 0), problem);
        return;
    }
    voiding.number = (uint16_t)(ctx->ledger->n_voids + 1u);
    ledger_emit(ctx, LEDGER_ENTRY_VOIDED, &voiding, sizeof voiding);
}

static int64_t difference_of(const ledger_slice_t *ledger, const ledger_count_t *count) {
    return (int64_t)count->counted_cents - ledger_balance(ledger);
}

static bool settles(const ledger_slice_t *ledger, const ledger_count_t *count) {
    return (count->flags & LEDGER_COUNT_SETTLE) != 0 && difference_of(ledger, count) != 0;
}

static uint8_t settle_problem(const ledger_slice_t *ledger, const ledger_count_t *count) {
    int64_t difference = difference_of(ledger, count);
    if (!settles(ledger, count)) return LEDGER_VALID;
    if (difference > LEDGER_ENTRY_MAX_CENTS || difference < -(int64_t)LEDGER_ENTRY_MAX_CENTS) {
        return LEDGER_REJECT_BAD_AMOUNT;
    }
    return ledger->n_entries >= LEDGER_ENTRIES_CAP ? LEDGER_REJECT_FULL : LEDGER_VALID;
}

static uint8_t count_place_problem(const ledger_ctx_t *ctx, const ledger_count_t *count) {
    const ledger_slice_t *ledger = ctx->ledger;
    uint8_t problem;
    if (ledger_last_night_not_voided(ledger) > count->night) return LEDGER_REJECT_COUNT_NOT_LAST;
    if (ledger->n_counts >= LEDGER_COUNTS_CAP) return LEDGER_REJECT_FULL;
    problem = settle_problem(ledger, count);
    if (problem != LEDGER_VALID) return problem;
    return ledger_text_free(ctx->texts) < count->note_len ? LEDGER_REJECT_TEXTS_FULL : LEDGER_VALID;
}

static bool same_pieces(const ledger_count_t *stored, const ledger_count_t *count) {
    if (stored->coins_cents != count->coins_cents) return false;
    return memcmp(stored->pieces, count->pieces, sizeof count->pieces) == 0;
}

static bool same_import(const ledger_count_t *stored, const ledger_count_t *count) {
    uint8_t compared = LEDGER_COUNT_HAS_PIECES | LEDGER_COUNT_SETTLE | LEDGER_COUNT_PROVISIONAL;
    if (stored->night != count->night || stored->counted_cents != count->counted_cents) return false;
    if ((stored->flags & compared) != (count->flags & compared)) return false;
    return stored->note_len == count->note_len && same_pieces(stored, count);
}

static uint8_t count_refusal(const ledger_ctx_t *ctx, const ledger_count_t *count, bool imported) {
    uint8_t problem = ledger_count_problem(count, imported);
    uint32_t existing;
    if (problem != LEDGER_VALID) return problem;
    existing = imported ? ledger_imported_count(ctx->ledger, count->night, count->import_key) : 0;
    if (existing != 0) {
        return same_import(ledger_count(ctx->ledger, existing), count) ? LEDGER_SAME : LEDGER_REJECT_IMPORT_CHANGED;
    }
    return count_place_problem(ctx, count);
}

static ledger_entry_t correction_of(const ledger_count_t *count, int64_t difference, uint32_t entry) {
    ledger_entry_t correction;
    memset(&correction, 0, sizeof correction);
    correction.entry = entry;
    correction.night = count->night;
    correction.amount_cents = (int32_t)(difference < 0 ? -difference : difference);
    correction.recorded_by = count->recorded_by;
    correction.recorded_utc = count->counted_utc;
    correction.direction = difference > 0 ? LEDGER_IN : LEDGER_OUT;
    correction.kind = LEDGER_KIND_CORRECTION;
    correction.category = LEDGER_CATEGORY_COUNT_RECONCILIATION;
    correction.flags = LEDGER_FLAG_FROM_COUNT;
    if ((count->flags & LEDGER_COUNT_IMPORTED) != 0) correction.flags |= LEDGER_FLAG_IMPORTED;
    return correction;
}

static void emit_count(const ledger_ctx_t *ctx, ledger_count_t count, bool imported) {
    const ledger_slice_t *ledger = ctx->ledger;
    int64_t difference = difference_of(ledger, &count);
    bool settle = settles(ledger, &count);
    ledger_entry_t correction;
    count.count = ledger->n_counts + 1u;
    count.book_cents = ledger_balance(ledger);
    count.correction_entry = settle ? ledger->n_entries + 1u : 0;
    if (imported) count.flags = (uint8_t)(count.flags | LEDGER_COUNT_IMPORTED);
    ledger_emit(ctx, LEDGER_COUNT_RECORDED, &count, sizeof count);
    if (!settle) return;
    correction = correction_of(&count, difference, count.correction_entry);
    ledger_emit(ctx, LEDGER_ENTRY_ADDED, &correction, sizeof correction);
}

static void react_count(const ledger_ctx_t *ctx, uint16_t type, bool imported) {
    ledger_count_t count;
    uint8_t problem;
    if (!ev_get(ctx->command, ledger_row(type), &count, sizeof count)) return;
    problem = count_refusal(ctx, &count, imported);
    if (problem == LEDGER_SAME) return;
    if (problem != LEDGER_VALID) {
        ledger_reject(ctx, ledger_rejection(0, count.night, count.import_key), problem);
        return;
    }
    emit_count(ctx, count, imported);
}

void ledger_react_count(const ledger_ctx_t *ctx) {
    react_count(ctx, LEDGER_RECORD_COUNT, false);
}

void ledger_react_imported_count(const ledger_ctx_t *ctx) {
    react_count(ctx, LEDGER_PUT_IMPORTED_COUNT, true);
}
