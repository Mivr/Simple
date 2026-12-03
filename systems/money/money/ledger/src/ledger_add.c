#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ledger/src/ledger_glue.h"

static bool ledger_add_shape(const money_ledger_add *add, ev_bytes counterparty, int64_t seconds) {
    if (add->reserved[0] != 0u || add->reserved[1] != 0u || add->reserved[2] != 0u) return false;
    if ((add->flags & ~LEDGER_SHARED_FLAG_BEFORE_COUNT) != 0) return false;
    if (!money_ledger_shared_combination_ok(add->direction, add->kind, add->category, add->till)) return false;
    return ledger_recorder_known(add->call.ticket.person, seconds) && ledger_printable(counterparty);
}

static uint8_t ledger_add_fields(const money_ledger_add *add, ev_bytes counterparty, int64_t seconds) {
    if (!ledger_add_shape(add, counterparty, seconds)) return LEDGER_REASON_BAD_FIELD;
    if (!ledger_night_recorded(add->night, seconds)) return LEDGER_REASON_BAD_NIGHT;
    if (add->amount_cents < 1 || add->amount_cents > LEDGER_SHARED_ENTRY_MAX_CENTS) return LEDGER_REASON_BAD_AMOUNT;
    return LEDGER_VALID;
}

static uint8_t ledger_replaces_problem(const money_ledger_shared_ledger *book, uint32_t replaces) {
    const money_ledger_shared_void *voided;
    if (replaces == 0u) return LEDGER_VALID;
    if (money_ledger_shared_entry(book, replaces) == NULL) return LEDGER_REASON_UNKNOWN;
    voided = money_ledger_shared_void_of(book, replaces);
    if (voided == NULL) return LEDGER_REASON_NOT_VOIDED;
    return voided->replaced_by != 0u ? LEDGER_REASON_ALREADY_REPLACED : LEDGER_VALID;
}

static uint8_t ledger_place_problem(const money_ledger_shared_ledger *book, const money_ledger_add *add) {
    uint32_t position;
    if (add->kind == LEDGER_SHARED_KIND_OPENING && (book->n_entries > 0u || book->n_counts > 0u)) {
        return LEDGER_REASON_NOT_EMPTY;
    }
    if ((add->flags & LEDGER_SHARED_FLAG_BEFORE_COUNT) != 0) return LEDGER_VALID;
    position = money_ledger_shared_entry_position(book, add->night, add->flags, 0);
    return money_ledger_shared_count_follows(book, position) ? LEDGER_REASON_BEFORE_COUNT : LEDGER_VALID;
}

static uint8_t ledger_add_problem(const money_ledger_shared_ledger *book, const money_ledger_add *add,
                                  const ledger_texts *texts, int64_t seconds) {
    uint8_t problem = ledger_add_fields(add, texts->first, seconds);
    if (problem == LEDGER_VALID) problem = ledger_replaces_problem(book, add->replaces);
    if (problem == LEDGER_VALID) problem = ledger_place_problem(book, add);
    if (problem != LEDGER_VALID) return problem;
    if (book->n_entries >= LEDGER_SHARED_ENTRIES_CAP) return LEDGER_REASON_FULL;
    if (ledger_text_free(book) < texts->first.len + texts->second.len) return LEDGER_REASON_TEXTS_FULL;
    return LEDGER_VALID;
}

static money_ledger_entry_added ledger_added_of(const money_ledger_add *add, uint32_t entry, const ledger_texts *texts) {
    money_ledger_entry_added added = {.entry = entry, .night = add->night, .amount_cents = add->amount_cents,
                                      .recorded_by = add->call.ticket.person, .replaces = add->replaces,
                                      .direction = add->direction, .kind = add->kind, .category = add->category,
                                      .till = add->till, .counterparty_bytes = (uint16_t)texts->first.len,
                                      .note_bytes = (uint16_t)texts->second.len, .flags = add->flags};
    if (!ledger_utf8(texts->second)) {
        added.note_bytes = 0;
        added.text_missing = 1;
    }
    return added;
}

static ledger_request ledger_add_request(const money_ledger_add *add) {
    ledger_request request = {.call = &add->call, .command = MONEY_LEDGER_COMMAND_ADD_ENTRY, .flags = add->flags,
                              .named = add->replaces, .replaces = add->replaces, .night = add->night};
    return request;
}

static void ledger_add_run(ev_out *out, const money_ledger_shared_ledger *book, const money_ledger_add *add,
                           const ledger_texts *texts) {
    ledger_request request = ledger_add_request(add);
    uint32_t entry = book->n_entries + 1u;
    money_ledger_entry_added added = ledger_added_of(add, entry, texts);
    if (!ledger_emit_entry(out, &added, texts)) return;
    (void)ledger_answer(out, &request, entry);
}

void ledger_on_add(const ev_view *view, const ev_head *head, const money_ledger_add *event, ev_out *out) {
    const money_ledger_shared_ledger *book = ledger_read_ledger(view);
    ledger_request request = ledger_add_request(event);
    ledger_texts texts;
    uint8_t problem = LEDGER_REASON_BAD_FIELD;
    if (book == NULL || !ledger_call_holds(&event->call)) return;
    if (event->counterparty_bytes <= LEDGER_SHARED_COUNTERPARTY_MAX && event->note_bytes <= LEDGER_SHARED_NOTE_MAX &&
        ledger_split(view, event->counterparty_bytes, event->note_bytes, &texts)) {
        problem = ledger_add_problem(book, event, &texts, ledger_seconds(head));
    }
    if (problem != LEDGER_VALID) {
        (void)ledger_refuse(out, &request, problem);
        return;
    }
    ledger_add_run(out, book, event, &texts);
}
