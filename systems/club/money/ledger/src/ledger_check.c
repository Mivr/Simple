#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/ledger/src/ledger_internal.h"

enum { LEDGER_FIRST_PRINTABLE = 0x20, LEDGER_DELETE = 0x7F };

static const uint8_t ledger_count_command_flags = LEDGER_COUNT_HAS_PIECES | LEDGER_COUNT_SETTLE;

bool ledger_night_ok(int32_t night) {
    return night >= LEDGER_NIGHT_MIN && night <= LEDGER_NIGHT_MAX;
}

size_t ledger_text_len(const char *text, size_t cap) {
    size_t len = 0;
    while (len < cap && text[len] != 0) len++;
    return len;
}

static bool byte_printable(char byte) {
    unsigned char value = (unsigned char)byte;
    return value >= LEDGER_FIRST_PRINTABLE && value != LEDGER_DELETE;
}

bool ledger_text_ok(const char *text, size_t cap) {
    size_t len = ledger_text_len(text, cap);
    size_t slot;
    for (slot = 0; slot < len; slot++) {
        if (!byte_printable(text[slot])) return false;
    }
    for (slot = len; slot < cap; slot++) {
        if (text[slot] != 0) return false;
    }
    return true;
}

static bool entry_person_ok(const ledger_entry_t *entry, bool imported) {
    if (imported) return entry->recorded_by == 0 && entry->recorded_utc == 0 && entry->replaces == 0;
    return entry->recorded_by != 0 && entry->recorded_utc > 0;
}

static bool entry_key_ok(const ledger_entry_t *entry, bool imported) {
    if (!imported) return entry->import_key == 0;
    return (entry->kind == LEDGER_KIND_OPENING) == (entry->import_key == 0);
}

static bool entry_shape_ok(const ledger_entry_t *entry, bool imported) {
    uint8_t allowed = imported ? LEDGER_FLAG_PROVISIONAL : LEDGER_FLAG_BEFORE_COUNT;
    if (entry->entry != 0 || entry->reserved != 0 || (entry->flags & ~allowed) != 0) return false;
    if (!ledger_combination_ok(entry->direction, entry->kind, entry->category, entry->till)) return false;
    if (!entry_person_ok(entry, imported) || !entry_key_ok(entry, imported)) return false;
    return entry->note_len <= LEDGER_NOTE_MAX && ledger_text_ok(entry->counterparty, LEDGER_COUNTERPARTY_MAX);
}

static bool entry_night_ok(const ledger_entry_t *entry, bool imported) {
    if (!ledger_night_ok(entry->night)) return false;
    return imported || entry->night <= eutime_night(entry->recorded_utc, CLUB_UTC_OFFSET_S);
}

static bool entry_amount_ok(const ledger_entry_t *entry, bool imported) {
    int32_t least = imported ? 0 : 1;
    return entry->amount_cents >= least && entry->amount_cents <= LEDGER_ENTRY_MAX_CENTS;
}

uint8_t ledger_entry_problem(const ledger_entry_t *entry, bool imported) {
    if (!entry_shape_ok(entry, imported)) return LEDGER_REJECT_BAD_FIELD;
    if (!entry_night_ok(entry, imported)) return LEDGER_REJECT_BAD_NIGHT;
    if (!entry_amount_ok(entry, imported)) return LEDGER_REJECT_BAD_AMOUNT;
    return LEDGER_VALID;
}

static bool reason_ok(const ledger_void_t *voiding) {
    size_t slot;
    if (voiding->reason_len == 0 || voiding->reason_len > LEDGER_REASON_MAX) return false;
    for (slot = 0; slot < LEDGER_REASON_MAX; slot++) {
        bool inside = slot < voiding->reason_len;
        if (inside && !byte_printable(voiding->reason[slot])) return false;
        if (!inside && voiding->reason[slot] != 0) return false;
    }
    return true;
}

uint8_t ledger_void_problem(const ledger_void_t *voiding) {
    if (voiding->entry == 0 || voiding->voided_by == 0 || voiding->voided_utc <= 0) return LEDGER_REJECT_BAD_FIELD;
    if (voiding->number != 0 || (voiding->flags & ~LEDGER_FLAG_BEFORE_COUNT) != 0) return LEDGER_REJECT_BAD_FIELD;
    return reason_ok(voiding) ? LEDGER_VALID : LEDGER_REJECT_BAD_FIELD;
}

static bool reserved2_zero(const ledger_count_t *count) {
    size_t slot;
    for (slot = 0; slot < sizeof count->reserved2; slot++) {
        if (count->reserved2[slot] != 0) return false;
    }
    return true;
}

static bool pieces_zero(const ledger_count_t *count) {
    size_t slot;
    for (slot = 0; slot < LEDGER_DENOMINATIONS; slot++) {
        if (count->pieces[slot] != 0) return false;
    }
    return count->coins_cents == 0;
}

static bool count_person_ok(const ledger_count_t *count, bool imported) {
    if (imported) return count->recorded_by == 0 && count->counted_utc == 0 && count->import_key != 0;
    return count->recorded_by != 0 && count->counted_utc > 0 && count->import_key == 0;
}

static bool count_shape_ok(const ledger_count_t *count, bool imported) {
    uint8_t allowed = imported ? ledger_count_command_flags | LEDGER_COUNT_PROVISIONAL : ledger_count_command_flags;
    if (count->count != 0 || count->book_cents != 0 || count->correction_entry != 0) return false;
    if (count->reserved != 0 || !reserved2_zero(count) || (count->flags & ~allowed) != 0) return false;
    if (!count_person_ok(count, imported) || count->note_len > LEDGER_NOTE_MAX) return false;
    return (count->flags & LEDGER_COUNT_HAS_PIECES) != 0 || pieces_zero(count);
}

static bool count_night_ok(const ledger_count_t *count, bool imported) {
    if (!ledger_night_ok(count->night)) return false;
    return imported || count->night <= eutime_night(count->counted_utc, CLUB_UTC_OFFSET_S);
}

static bool pieces_sum_to_count(const ledger_count_t *count) {
    int64_t sum = count->coins_cents;
    size_t slot;
    for (slot = 0; slot < LEDGER_DENOMINATIONS; slot++) {
        if (count->pieces[slot] > LEDGER_PIECES_MAX) return false;
        sum += (int64_t)count->pieces[slot] * ledger_denomination_cents[slot];
    }
    return (count->flags & LEDGER_COUNT_HAS_PIECES) == 0 || sum == count->counted_cents;
}

static bool count_amount_ok(const ledger_count_t *count) {
    if (count->counted_cents < 0 || count->counted_cents > LEDGER_COUNT_MAX_CENTS) return false;
    return count->coins_cents >= 0 && pieces_sum_to_count(count);
}

uint8_t ledger_count_problem(const ledger_count_t *count, bool imported) {
    if (!count_shape_ok(count, imported)) return LEDGER_REJECT_BAD_FIELD;
    if (!count_night_ok(count, imported)) return LEDGER_REJECT_BAD_NIGHT;
    if (!count_amount_ok(count)) return LEDGER_REJECT_BAD_AMOUNT;
    return LEDGER_VALID;
}

bool ledger_entry_fact_ok(const ledger_entry_t *entry) {
    if (!ledger_combination_ok(entry->direction, entry->kind, entry->category, entry->till)) return false;
    return ledger_night_ok(entry->night) && entry->amount_cents >= 0 &&
           entry->amount_cents <= LEDGER_ENTRY_MAX_CENTS;
}

bool ledger_count_fact_ok(const ledger_count_t *count) {
    return ledger_night_ok(count->night) && count->counted_cents >= 0 &&
           count->counted_cents <= LEDGER_COUNT_MAX_CENTS;
}
