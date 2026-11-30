#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

enum { LEDGER_NIGHT_BYTES = 4, LEDGER_KEY_AT = 4, LEDGER_KEY_BYTES = 4, LEDGER_IMPORT_OWNER_USED = 8 };

typedef struct {
    uint32_t record;
    uint32_t import_key;
    uint8_t field;
    const ledger_text_ref_t *ref;
} ledger_owner_t;

static uint32_t little_endian(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static bool import_owner_ok(const uint8_t owner[TEXTPARTS_OWNER_BYTES]) {
    size_t slot;
    for (slot = LEDGER_IMPORT_OWNER_USED; slot < TEXTPARTS_OWNER_BYTES; slot++) {
        if (owner[slot] != 0) return false;
    }
    return true;
}

static uint8_t resolve_imported(const ledger_ctx_t *ctx, const textparts_part_t *part, ledger_owner_t *owner) {
    uint32_t night_bits = little_endian(&part->owner[0]);
    int32_t night;
    owner->import_key = little_endian(&part->owner[LEDGER_KEY_AT]);
    if (!import_owner_ok(part->owner)) return LEDGER_REJECT_BAD_FIELD;
    memcpy(&night, &night_bits, sizeof night);
    if (part->field == LEDGER_TEXT_IMPORTED_ENTRY_NOTE) {
        owner->field = LEDGER_TEXT_ENTRY_NOTE;
        owner->record = ledger_imported_entry(ctx->ledger, night, owner->import_key);
    } else {
        owner->field = LEDGER_TEXT_COUNT_NOTE;
        owner->record = ledger_imported_count(ctx->ledger, night, owner->import_key);
    }
    return owner->record == 0 ? LEDGER_REJECT_UNKNOWN : LEDGER_VALID;
}

static uint8_t resolve_direct(const ledger_ctx_t *ctx, const textparts_part_t *part, ledger_owner_t *owner) {
    uint32_t number = 0;
    if (!club_id_to_u32(part->owner, &number)) return LEDGER_REJECT_BAD_FIELD;
    owner->field = part->field;
    owner->record = number;
    if (part->field == LEDGER_TEXT_ENTRY_NOTE) {
        return ledger_entry(ctx->ledger, number) == NULL ? LEDGER_REJECT_UNKNOWN : LEDGER_VALID;
    }
    return ledger_count(ctx->ledger, number) == NULL ? LEDGER_REJECT_UNKNOWN : LEDGER_VALID;
}

static uint8_t resolve(const ledger_ctx_t *ctx, const textparts_part_t *part, ledger_owner_t *owner) {
    uint8_t problem;
    memset(owner, 0, sizeof *owner);
    if (!textparts_part_ok(part)) return LEDGER_REJECT_BAD_FIELD;
    if (part->field < LEDGER_TEXT_ENTRY_NOTE || part->field > LEDGER_TEXT_IMPORTED_COUNT_NOTE) {
        return LEDGER_REJECT_BAD_FIELD;
    }
    if (part->field >= LEDGER_TEXT_IMPORTED_ENTRY_NOTE) {
        problem = resolve_imported(ctx, part, owner);
    } else {
        problem = resolve_direct(ctx, part, owner);
    }
    if (problem != LEDGER_VALID) return problem;
    owner->ref = owner->field == LEDGER_TEXT_ENTRY_NOTE ? ledger_entry_ref(ctx->texts, owner->record)
                                                         : ledger_count_ref(ctx->texts, owner->record);
    return LEDGER_VALID;
}

static bool part_follows(const textparts_state_t *state, const textparts_part_t *part) {
    if (part->part == 0) return true;
    return state->n_parts == part->n_parts && state->next_part == part->part;
}

static uint8_t assembly_problem(const ledger_text_ref_t *ref, const textparts_part_t *part) {
    size_t slot = part->part == 0 ? 0 : ref->state.len;
    size_t end = slot + part->len;
    bool last = part->part + 1u == part->n_parts;
    if (!part_follows(&ref->state, part) || end > ref->note_len) return LEDGER_REJECT_TEXT_ORDER;
    return last && end < ref->note_len ? LEDGER_REJECT_TEXT_ORDER : LEDGER_VALID;
}

static uint8_t text_problem(const ledger_ctx_t *ctx, const textparts_part_t *part, ledger_owner_t *owner) {
    uint8_t problem = resolve(ctx, part, owner);
    if (problem != LEDGER_VALID) return problem;
    if (owner->ref == NULL || owner->ref->note_len == 0) return LEDGER_REJECT_TEXT_ORDER;
    if (ledger_ref_complete(owner->ref)) {
        return ledger_part_matches(ledger_ref_note(ctx->texts, owner->ref), part) ? LEDGER_SAME
                                                                                   : LEDGER_REJECT_TEXT_DONE;
    }
    return assembly_problem(owner->ref, part);
}

void ledger_react_text(const ledger_ctx_t *ctx) {
    textparts_part_t part;
    ledger_owner_t owner;
    uint8_t problem;
    if (!ev_get(ctx->command, ledger_row(LEDGER_PUT_TEXT), &part, sizeof part)) return;
    problem = text_problem(ctx, &part, &owner);
    if (problem == LEDGER_SAME) return;
    if (problem != LEDGER_VALID) {
        ledger_rejected_t rejected = ledger_rejection(owner.record, 0, owner.import_key);
        rejected.field = part.field;
        ledger_reject(ctx, rejected, problem);
        return;
    }
    club_id_from_u32(part.owner, owner.record);
    part.field = owner.field;
    ledger_emit(ctx, LEDGER_TEXT_SET, &part, sizeof part);
}
