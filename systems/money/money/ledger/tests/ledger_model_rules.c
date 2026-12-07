#include "systems/money/money/ledger/tests/ledger_model.h"

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { MODEL_OFFSET_S = 7200 };

bool model_recorder_known(uint32_t person, int64_t seconds) {
    return person != 0u && seconds > 0;
}

bool model_night_ok(int32_t night, int64_t seconds) {
    if (night < LEDGER_SHARED_NIGHT_MIN || night > LEDGER_SHARED_NIGHT_MAX) return false;
    return night <= eutime_night(seconds, MODEL_OFFSET_S);
}

bool model_printable(const unsigned char *text, uint32_t bytes) {
    for (uint32_t place = 0; place < bytes; place++) {
        if (text[place] < 0x20u || text[place] == 0x7Fu) return false;
    }
    return true;
}

bool model_utf8(const unsigned char *text, uint32_t bytes) {
    uint32_t place = 0;
    while (place < bytes) {
        size_t length = json_utf8_seq_len(text + place, bytes - place);
        if (length == 0) return false;
        place += (uint32_t)length;
    }
    return true;
}

uint32_t model_text_free(const money_ledger_shared_ledger *ledger) {
    if (ledger->pool_used >= LEDGER_SHARED_TEXT_POOL) return 0;
    return LEDGER_SHARED_TEXT_POOL - ledger->pool_used;
}

const money_ledger_shared_record *ledger_model_entry(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    if (entry == 0u || entry > ledger->n_entries || entry > LEDGER_SHARED_ENTRIES_CAP) return NULL;
    return &ledger->entries[entry - 1u];
}

static uint32_t model_lines(const money_ledger_shared_ledger *ledger) {
    uint32_t entries = ledger->n_entries > LEDGER_SHARED_ENTRIES_CAP ? LEDGER_SHARED_ENTRIES_CAP : ledger->n_entries;
    uint32_t counts = ledger->n_counts > LEDGER_SHARED_COUNTS_CAP ? LEDGER_SHARED_COUNTS_CAP : ledger->n_counts;
    return entries + counts;
}

int64_t model_balance(const money_ledger_shared_ledger *ledger) {
    int64_t balance = 0;
    for (uint32_t slot = 0; slot < model_lines(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        const money_ledger_shared_record *record;
        if (line >= LEDGER_SHARED_ORDER_COUNT_BASE) continue;
        record = &ledger->entries[line];
        if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) continue;
        balance += record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : record->amount_cents;
    }
    return balance;
}

static const money_ledger_shared_void *model_void_of(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    uint32_t used = ledger->n_voids > LEDGER_SHARED_VOIDS_CAP ? LEDGER_SHARED_VOIDS_CAP : ledger->n_voids;
    if (ledger_model_entry(ledger, entry) == NULL) return NULL;
    for (uint32_t slot = 0; slot < used; slot++) {
        if (ledger->voids[slot].entry == entry) return &ledger->voids[slot];
    }
    return NULL;
}

static uint32_t model_line_index(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    uint32_t slot = model_lines(ledger);
    while (slot > 0u) {
        slot--;
        if ((uint32_t)ledger->order[slot] == entry - 1u) return slot;
    }
    return UINT32_MAX;
}

static bool model_add_shape(const model_run *run, const money_ledger_add *add) {
    if (add->reserved[0] != 0u || add->reserved[1] != 0u || add->reserved[2] != 0u) return false;
    if (add->flags != 0u && add->flags != LEDGER_SHARED_FLAG_BEFORE_COUNT) return false;
    if (!money_ledger_shared_combination_ok(add->direction, add->kind, add->category, add->till)) return false;
    if (!model_recorder_known(add->call.ticket.person, run->seconds)) return false;
    return model_printable(run->tail, add->counterparty_bytes);
}

static uint8_t model_add_values(const model_run *run, const money_ledger_add *add) {
    if (add->counterparty_bytes > LEDGER_SHARED_COUNTERPARTY_MAX || add->note_bytes > LEDGER_SHARED_NOTE_MAX) {
        return LEDGER_REASON_BAD_FIELD;
    }
    if ((uint32_t)add->counterparty_bytes + add->note_bytes != run->tail_bytes) return LEDGER_REASON_BAD_FIELD;
    if (!model_add_shape(run, add)) return LEDGER_REASON_BAD_FIELD;
    if (!model_night_ok(add->night, run->seconds)) return LEDGER_REASON_BAD_NIGHT;
    if (add->amount_cents <= 0 || add->amount_cents > LEDGER_SHARED_ENTRY_MAX_CENTS) return LEDGER_REASON_BAD_AMOUNT;
    return MODEL_VALID;
}

static uint8_t model_replacing(const money_ledger_shared_ledger *ledger, uint32_t replaces) {
    const money_ledger_shared_void *voided = model_void_of(ledger, replaces);
    if (replaces == 0u) return MODEL_VALID;
    if (ledger_model_entry(ledger, replaces) == NULL) return LEDGER_REASON_UNKNOWN;
    if (voided == NULL) return LEDGER_REASON_NOT_VOIDED;
    return voided->replaced_by == 0u ? MODEL_VALID : LEDGER_REASON_ALREADY_REPLACED;
}

uint8_t model_add_problem(const model_run *run, const money_ledger_add *add) {
    const money_ledger_shared_ledger *ledger = run->ledger;
    uint8_t problem = model_add_values(run, add);
    if (problem == MODEL_VALID) problem = model_replacing(ledger, add->replaces);
    if (problem != MODEL_VALID) return problem;
    if (add->kind == LEDGER_SHARED_KIND_OPENING && (ledger->n_entries != 0u || ledger->n_counts != 0u)) {
        return LEDGER_REASON_NOT_EMPTY;
    }
    if (add->flags == 0u &&
        money_ledger_shared_count_follows(ledger, money_ledger_shared_entry_position(ledger, add->night, 0, 0))) {
        return LEDGER_REASON_BEFORE_COUNT;
    }
    if (ledger->n_entries >= LEDGER_SHARED_ENTRIES_CAP) return LEDGER_REASON_FULL;
    if (model_text_free(ledger) < run->tail_bytes) return LEDGER_REASON_TEXTS_FULL;
    return MODEL_VALID;
}

static bool model_void_shape(const model_run *run, const money_ledger_void *voiding) {
    if (voiding->entry == 0u || voiding->reserved[0] != 0u || voiding->reserved[1] != 0u) return false;
    if (voiding->flags != 0u && voiding->flags != LEDGER_SHARED_FLAG_BEFORE_COUNT) return false;
    if (!model_recorder_known(voiding->call.ticket.person, run->seconds)) return false;
    if (voiding->reason_bytes != run->tail_bytes || voiding->reason_bytes == 0u) return false;
    return voiding->reason_bytes <= LEDGER_SHARED_REASON_MAX && model_printable(run->tail, run->tail_bytes);
}

uint8_t model_void_problem(const model_run *run, const money_ledger_void *voiding) {
    const money_ledger_shared_ledger *ledger = run->ledger;
    const money_ledger_shared_record *record = ledger_model_entry(ledger, voiding->entry);
    if (!model_void_shape(run, voiding)) return LEDGER_REASON_BAD_FIELD;
    if (record == NULL) return LEDGER_REASON_UNKNOWN;
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) return LEDGER_REASON_ALREADY_VOIDED;
    if (voiding->flags == 0u &&
        money_ledger_shared_count_follows(ledger, model_line_index(ledger, voiding->entry) + 1u)) {
        return LEDGER_REASON_BEFORE_COUNT;
    }
    if (ledger->n_voids >= LEDGER_SHARED_VOIDS_CAP) return LEDGER_REASON_FULL;
    return model_text_free(ledger) < run->tail_bytes ? LEDGER_REASON_TEXTS_FULL : MODEL_VALID;
}

static bool model_count_shape(const model_run *run, const money_ledger_count *count) {
    bool pieces = (count->flags & LEDGER_SHARED_COUNT_HAS_PIECES) != 0u;
    if ((count->flags & ~(LEDGER_SHARED_COUNT_HAS_PIECES | LEDGER_SHARED_COUNT_SETTLE)) != 0u) return false;
    for (uint32_t slot = 0; slot < sizeof count->reserved; slot++) {
        if (count->reserved[slot] != 0u) return false;
    }
    for (uint32_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS && !pieces; slot++) {
        if (count->pieces[slot] != 0u) return false;
    }
    if (!pieces && count->coins_cents != 0) return false;
    return model_recorder_known(count->call.ticket.person, run->seconds);
}

static bool model_pieces_ok(const money_ledger_count *count) {
    int64_t total = count->coins_cents;
    if (count->coins_cents < 0) return false;
    for (uint32_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS; slot++) {
        if (count->pieces[slot] > MONEY_PIECES_MAX) return false;
        total += (int64_t)count->pieces[slot] * money_ledger_shared_denomination_cents[slot];
    }
    return (count->flags & LEDGER_SHARED_COUNT_HAS_PIECES) == 0u || total == count->counted_cents;
}

static uint8_t model_count_values(const model_run *run, const money_ledger_count *count) {
    if (count->note_bytes > LEDGER_SHARED_NOTE_MAX || count->note_bytes != run->tail_bytes) return LEDGER_REASON_BAD_FIELD;
    if (!model_count_shape(run, count)) return LEDGER_REASON_BAD_FIELD;
    if (!model_night_ok(count->night, run->seconds)) return LEDGER_REASON_BAD_NIGHT;
    if (count->counted_cents < 0 || count->counted_cents > LEDGER_SHARED_COUNT_MAX_CENTS) return LEDGER_REASON_BAD_AMOUNT;
    return model_pieces_ok(count) ? MODEL_VALID : LEDGER_REASON_BAD_AMOUNT;
}

static uint8_t model_settling(const money_ledger_shared_ledger *ledger, const money_ledger_count *count) {
    int64_t difference = (int64_t)count->counted_cents - model_balance(ledger);
    if ((count->flags & LEDGER_SHARED_COUNT_SETTLE) == 0u || difference == 0) return MODEL_VALID;
    if (difference > LEDGER_SHARED_ENTRY_MAX_CENTS || difference < -LEDGER_SHARED_ENTRY_MAX_CENTS) {
        return LEDGER_REASON_BAD_AMOUNT;
    }
    return ledger->n_entries >= LEDGER_SHARED_ENTRIES_CAP ? LEDGER_REASON_FULL : MODEL_VALID;
}

uint8_t model_count_problem(const model_run *run, const money_ledger_count *count) {
    const money_ledger_shared_ledger *ledger = run->ledger;
    uint8_t problem = model_count_values(run, count);
    if (problem != MODEL_VALID) return problem;
    if (money_ledger_shared_last_night_not_voided(ledger) > count->night) return LEDGER_REASON_COUNT_NOT_LAST;
    if (ledger->n_counts >= LEDGER_SHARED_COUNTS_CAP) return LEDGER_REASON_FULL;
    problem = model_settling(ledger, count);
    if (problem != MODEL_VALID) return problem;
    return model_text_free(ledger) < run->tail_bytes ? LEDGER_REASON_TEXTS_FULL : MODEL_VALID;
}
