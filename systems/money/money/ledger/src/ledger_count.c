#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/ledger/src/ledger_glue.h"

static const uint8_t ledger_count_flags = LEDGER_SHARED_COUNT_HAS_PIECES | LEDGER_SHARED_COUNT_SETTLE;

static bool ledger_no_pieces(const money_ledger_count *count) {
    for (uint32_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS; slot++) {
        if (count->pieces[slot] != 0u) return false;
    }
    return count->coins_cents == 0;
}

static bool ledger_count_shape(const money_ledger_count *count, int64_t seconds) {
    for (uint32_t slot = 0; slot < sizeof count->reserved; slot++) {
        if (count->reserved[slot] != 0u) return false;
    }
    if ((count->flags & ~ledger_count_flags) != 0) return false;
    if (!ledger_recorder_known(count->call.ticket.person, seconds)) return false;
    return (count->flags & LEDGER_SHARED_COUNT_HAS_PIECES) != 0 || ledger_no_pieces(count);
}

static bool ledger_pieces_make_count(const money_ledger_count *count) {
    int64_t sum = count->coins_cents;
    for (uint32_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS; slot++) {
        if (count->pieces[slot] > LEDGER_PIECES_MAX) return false;
        sum += (int64_t)count->pieces[slot] * money_ledger_shared_denomination_cents[slot];
    }
    return (count->flags & LEDGER_SHARED_COUNT_HAS_PIECES) == 0 || sum == count->counted_cents;
}

static uint8_t ledger_count_fields(const money_ledger_count *count, int64_t seconds) {
    if (!ledger_count_shape(count, seconds)) return LEDGER_REASON_BAD_FIELD;
    if (!ledger_night_recorded(count->night, seconds)) return LEDGER_REASON_BAD_NIGHT;
    if (count->counted_cents < 0 || count->counted_cents > LEDGER_SHARED_COUNT_MAX_CENTS) return LEDGER_REASON_BAD_AMOUNT;
    if (count->coins_cents < 0 || !ledger_pieces_make_count(count)) return LEDGER_REASON_BAD_AMOUNT;
    return LEDGER_VALID;
}

static uint8_t ledger_count_place(const money_ledger_shared_ledger *book, const money_ledger_count *count,
                                  uint32_t note_bytes, const ledger_settlement *settlement) {
    if (money_ledger_shared_last_night_not_voided(book) > count->night) return LEDGER_REASON_COUNT_NOT_LAST;
    if (book->n_counts >= LEDGER_SHARED_COUNTS_CAP) return LEDGER_REASON_FULL;
    if (settlement->settles && !settlement->sized) return LEDGER_REASON_BAD_AMOUNT;
    if (settlement->settles && book->n_entries >= LEDGER_SHARED_ENTRIES_CAP) return LEDGER_REASON_FULL;
    if (ledger_text_free(book) < note_bytes) return LEDGER_REASON_TEXTS_FULL;
    return LEDGER_VALID;
}

static money_ledger_count_recorded ledger_recorded_of(const money_ledger_shared_ledger *book,
                                                      const money_ledger_count *count, ev_bytes note, bool settles) {
    money_ledger_count_recorded recorded = {.count = book->n_counts + 1u, .night = count->night,
                                            .counted_cents = count->counted_cents,
                                            .recorded_by = count->call.ticket.person,
                                            .book_cents = money_ledger_shared_balance(book),
                                            .correction_entry = settles ? book->n_entries + 1u : 0u,
                                            .coins_cents = count->coins_cents, .note_bytes = (uint16_t)note.len,
                                            .flags = count->flags};
    memcpy(recorded.pieces, count->pieces, sizeof recorded.pieces);
    if (!ledger_utf8(note)) {
        recorded.note_bytes = 0;
        recorded.text_missing = 1;
    }
    return recorded;
}

static bool ledger_emit_count(ev_out *out, const money_ledger_count_recorded *recorded, ev_bytes note) {
    unsigned char *tail = ledger_emit_money_ledger_count_recorded(out, recorded, recorded->note_bytes);
    if (tail == NULL) return false;
    if (recorded->note_bytes > 0u) memcpy(tail, note.bytes, recorded->note_bytes);
    ev_commit(out);
    return true;
}

static bool ledger_emit_correction(ev_out *out, const money_ledger_count_recorded *recorded, int64_t difference) {
    money_ledger_entry_added correction = {.entry = recorded->correction_entry, .night = recorded->night,
                                           .recorded_by = recorded->recorded_by,
                                           .direction = difference > 0 ? LEDGER_SHARED_IN : LEDGER_SHARED_OUT,
                                           .kind = LEDGER_SHARED_KIND_CORRECTION,
                                           .category = LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION,
                                           .flags = LEDGER_SHARED_FLAG_FROM_COUNT};
    correction.amount_cents = (int32_t)(difference > 0 ? difference : -difference);
    return ledger_emit_entry(out, &correction, NULL);
}

static ledger_request ledger_count_request(const money_ledger_count *count) {
    ledger_request request = {.call = &count->call, .command = MONEY_LEDGER_COMMAND_RECORD_COUNT, .flags = count->flags,
                              .night = count->night, .counted_cents = count->counted_cents};
    return request;
}

static void ledger_count_run(ev_out *out, const money_ledger_shared_ledger *book, const money_ledger_count *count,
                             ev_bytes note) {
    ledger_request request = ledger_count_request(count);
    ledger_settlement settlement = ledger_settlement_of(book, count->counted_cents, count->flags);
    uint8_t problem = ledger_count_place(book, count, note.len, &settlement);
    money_ledger_count_recorded recorded;
    if (problem != LEDGER_VALID) {
        (void)ledger_refuse(out, &request, problem);
        return;
    }
    recorded = ledger_recorded_of(book, count, note, settlement.settles);
    if (!ledger_emit_count(out, &recorded, note)) return;
    if (settlement.settles && !ledger_emit_correction(out, &recorded, settlement.difference)) return;
    (void)ledger_answer(out, &request, recorded.count);
}

void ledger_on_count(const ev_view *view, const ev_head *head, const money_ledger_count *event, ev_out *out) {
    const money_ledger_shared_ledger *book = ledger_read_ledger(view);
    ledger_request request = ledger_count_request(event);
    ledger_texts texts;
    uint8_t problem = LEDGER_REASON_BAD_FIELD;
    if (book == NULL || !ledger_call_holds(&event->call)) return;
    if (event->note_bytes <= LEDGER_SHARED_NOTE_MAX && ledger_split(view, 0, event->note_bytes, &texts)) {
        problem = ledger_count_fields(event, ledger_seconds(head));
    }
    if (problem != LEDGER_VALID) {
        (void)ledger_refuse(out, &request, problem);
        return;
    }
    ledger_count_run(out, book, event, texts.second);
}
