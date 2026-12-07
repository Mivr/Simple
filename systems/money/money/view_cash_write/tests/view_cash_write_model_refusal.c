#include "systems/money/money/view_cash_write/tests/view_cash_write_model.h"

#include <string.h>

enum { REASON_BAD_AMOUNT = 3, REASON_ALREADY_VOIDED = 5, REASON_NOT_VOIDED = 6, REASON_ALREADY_REPLACED = 7,
       REASON_BEFORE_COUNT = 8, REASON_COUNT_NOT_LAST = 9, REASON_NOT_EMPTY = 10, REASON_FULL = 12,
       REASON_TEXTS_FULL = 13 };

static uint32_t lines_used(const money_ledger_shared_ledger *ledger) {
    uint32_t entries = ledger->n_entries < LEDGER_SHARED_ENTRIES_CAP ? ledger->n_entries : LEDGER_SHARED_ENTRIES_CAP;
    uint32_t counts = ledger->n_counts < LEDGER_SHARED_COUNTS_CAP ? ledger->n_counts : LEDGER_SHARED_COUNTS_CAP;
    return entries + counts;
}

static bool is_count_line(uint16_t line) {
    return line >= LEDGER_SHARED_ORDER_COUNT_BASE;
}

static uint32_t first_count_after_night(const money_ledger_shared_ledger *ledger, int64_t night) {
    for (uint32_t slot = 0; slot < lines_used(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        uint32_t index = (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE);
        if (is_count_line(line) && index < LEDGER_SHARED_COUNTS_CAP && ledger->counts[index].night > night) return index + 1u;
    }
    return 0;
}

static int32_t line_night(const money_ledger_shared_ledger *ledger, uint16_t line) {
    uint32_t index = (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE);
    if (!is_count_line(line)) return ledger->entries[line].night;
    return index < LEDGER_SHARED_COUNTS_CAP ? ledger->counts[index].night : 0;
}

static bool line_from_night(const money_ledger_shared_ledger *ledger, uint16_t line, int32_t from) {
    int32_t night = line_night(ledger, line);
    return night >= from && night <= MONEY_NIGHT_MAX;
}

static uint32_t first_count_after_entry(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    bool seen = false;
    int32_t from = 0;
    if (entry < 1u || entry > ledger->n_entries || entry > LEDGER_SHARED_ENTRIES_CAP) return 0;
    from = ledger->entries[entry - 1u].night;
    for (uint32_t slot = 0; slot < lines_used(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        if (!line_from_night(ledger, line, from)) continue;
        if (!is_count_line(line) && (uint32_t)line + 1u == entry) seen = true;
        if (seen && is_count_line(line)) return (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
    }
    return 0;
}

static const money_ledger_shared_void *void_of(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    uint32_t held = ledger->n_voids < LEDGER_SHARED_VOIDS_CAP ? ledger->n_voids : LEDGER_SHARED_VOIDS_CAP;
    for (uint32_t index = 0; index < held; index++) {
        if (ledger->voids[index].entry == entry) return &ledger->voids[index];
    }
    return NULL;
}

static int64_t count_night(const money_ledger_shared_ledger *ledger, uint32_t count) {
    return count >= 1u && count <= ledger->n_counts && count <= LEDGER_SHARED_COUNTS_CAP ? ledger->counts[count - 1u].night : -1;
}

static void entry_refusal(const cwm_input *input, cwm_expect *expect) {
    const money_answered_cash_write *answered = input->answered;
    const money_ledger_shared_void *voided = void_of(input->ledger, answered->replaces);
    uint32_t count = first_count_after_night(input->ledger, answered->night);
    if (answered->reason == REASON_BEFORE_COUNT) {
        cwm_append(expect, "Refused: an entry for night ");
        cwm_date(expect, answered->night);
        cwm_append(expect, " would come before count ");
        cwm_unsigned(expect, count);
        cwm_append(expect, " of ");
        cwm_date(expect, count == 0u ? answered->night : count_night(input->ledger, count));
        cwm_append(expect, " and change its difference; give before_count true if that is intended. Nothing changed.\n");
    } else if (answered->reason == REASON_NOT_VOIDED) {
        cwm_append(expect, "Refused: entry ");
        cwm_unsigned(expect, answered->replaces);
        cwm_append(expect, " is not voided; void it first with void_cash_entry. Nothing changed.\n");
    } else {
        cwm_append(expect, "Refused: entry ");
        cwm_unsigned(expect, answered->replaces);
        cwm_append(expect, " was already replaced by entry ");
        cwm_unsigned(expect, voided == NULL ? 0u : voided->replaced_by);
        cwm_append(expect, ". Nothing changed.\n");
    }
}

static void entry_plain(const cwm_input *input, cwm_expect *expect) {
    uint8_t reason = input->answered->reason;
    if (reason == REASON_NOT_EMPTY) {
        cwm_append(expect, "Refused: an opening balance can only be the first line of an empty cash ledger. Nothing changed.\n");
    } else if (reason == REASON_FULL) {
        cwm_append(expect, "Refused: the cash ledger is full (6144 entries); nothing changed.\n");
    } else if (reason == REASON_TEXTS_FULL) {
        cwm_append(expect, "Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing changed.\n");
    } else {
        cwm_append(expect, "Refused: the entry is not valid (reason ");
        cwm_unsigned(expect, reason);
        cwm_append(expect, "); nothing changed.\n");
    }
}

static void void_voided(const cwm_input *input, cwm_expect *expect) {
    uint32_t entry = input->answered->subject;
    const money_ledger_shared_void *voided = void_of(input->ledger, entry);
    core_str_t name = {NULL, 0};
    core_str_t reason = money_ledger_shared_void_reason(input->ledger, entry);
    cwm_append(expect, "Refused: entry ");
    cwm_unsigned(expect, entry);
    cwm_append(expect, " is already voided (by ");
    if (voided != NULL) name = money_venue_person_name(input->venue, voided->voided_by);
    if (voided != NULL && name.len > 0u) cwm_append_bytes(expect, (const unsigned char *)name.ptr, name.len);
    if (voided != NULL && name.len == 0u) {
        cwm_append(expect, "person ");
        cwm_unsigned(expect, voided->voided_by);
    }
    if (voided != NULL) {
        cwm_append(expect, " ");
        cwm_local(expect, voided->voided_utc);
    }
    cwm_append(expect, ": ");
    cwm_append_bytes(expect, (const unsigned char *)reason.ptr, reason.len);
    cwm_append(expect, "); nothing changed.\n");
}

static void void_refusal(const cwm_input *input, cwm_expect *expect) {
    uint8_t reason = input->answered->reason;
    uint32_t entry = input->answered->subject;
    uint32_t count = first_count_after_entry(input->ledger, entry);
    if (reason == REASON_ALREADY_VOIDED) {
        void_voided(input, expect);
    } else if (reason == REASON_BEFORE_COUNT) {
        cwm_append(expect, "Refused: entry ");
        cwm_unsigned(expect, entry);
        cwm_append(expect, " lies before count ");
        cwm_unsigned(expect, count);
        cwm_append(expect, " of ");
        if (count != 0u) cwm_date(expect, count_night(input->ledger, count));
        cwm_append(expect, "; voiding it changes that count's difference. Give before_count true if that is intended. Nothing changed.\n");
    } else if (reason == REASON_FULL) {
        cwm_append(expect, "Refused: the list of voided entries is full (512); nothing changed.\n");
    } else if (reason == REASON_TEXTS_FULL) {
        cwm_append(expect, "Refused: the cash ledger's text space is full; give a shorter reason. Nothing changed.\n");
    } else {
        cwm_append(expect, "Refused: the void is not valid (reason ");
        cwm_unsigned(expect, reason);
        cwm_append(expect, "); nothing changed.\n");
    }
}

static void count_full(const cwm_input *input, cwm_expect *expect) {
    if (input->ledger->n_counts >= LEDGER_SHARED_COUNTS_CAP) {
        cwm_append(expect, "Refused: the list of cash counts is full (512); nothing changed.\n");
        return;
    }
    cwm_append(expect, "Refused: the cash ledger is full (6144 entries), so the difference cannot be booked; record the count "
                       "with book_difference false. Nothing changed.\n");
}

static void count_refusal(const cwm_input *input, cwm_expect *expect) {
    const money_answered_cash_write *answered = input->answered;
    int64_t gap = (int64_t)answered->counted_cents - cwm_balance(input->ledger);
    uint64_t size = gap < 0 ? (uint64_t)0 - (uint64_t)gap : (uint64_t)gap;
    if (answered->reason == REASON_COUNT_NOT_LAST) {
        cwm_append(expect, "Refused: the cash ledger already has lines for a later night (up to ");
        cwm_date(expect, money_ledger_shared_last_night_not_voided(input->ledger));
        cwm_append(expect, "); a count can only go at the end. Nothing changed.\n");
    } else if (answered->reason == REASON_FULL) {
        count_full(input, expect);
    } else if (answered->reason == REASON_BAD_AMOUNT && (answered->flags & 2u) != 0u && size > 2000000u) {
        cwm_append(expect, "Refused: the difference (");
        cwm_cents(expect, (int64_t)size);
        cwm_append(expect, ") is larger than one entry may be (20000.00); record the count with book_difference false. Nothing changed.\n");
    } else if (answered->reason == REASON_TEXTS_FULL) {
        cwm_append(expect, "Refused: the cash ledger's text space is full; record the count without a note. Nothing changed.\n");
    } else {
        cwm_append(expect, "Refused: the count is not valid (reason ");
        cwm_unsigned(expect, answered->reason);
        cwm_append(expect, "); nothing changed.\n");
    }
}

void cwm_refusal(const cwm_input *input, cwm_expect *expect) {
    uint16_t tool = input->answered->call.ticket.tool;
    uint8_t reason = input->answered->reason;
    if (tool == MONEY_TOOL_VOID_CASH_ENTRY) {
        void_refusal(input, expect);
    } else if (tool == MONEY_TOOL_RECORD_CASH_COUNT) {
        count_refusal(input, expect);
    } else if (reason == REASON_BEFORE_COUNT || reason == REASON_NOT_VOIDED || reason == REASON_ALREADY_REPLACED) {
        entry_refusal(input, expect);
    } else {
        entry_plain(input, expect);
    }
    expect->is_error = true;
    expect->whole = true;
}
