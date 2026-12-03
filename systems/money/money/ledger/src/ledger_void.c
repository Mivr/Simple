#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ledger/src/ledger_glue.h"

static bool ledger_void_shape(const money_ledger_void *voiding, ev_bytes reason, int64_t seconds) {
    if (voiding->entry == 0u || !ledger_recorder_known(voiding->call.ticket.person, seconds)) return false;
    if (voiding->reserved[0] != 0u || voiding->reserved[1] != 0u) return false;
    if ((voiding->flags & ~LEDGER_SHARED_FLAG_BEFORE_COUNT) != 0) return false;
    return reason.len >= 1u && reason.len <= LEDGER_SHARED_REASON_MAX && ledger_printable(reason);
}

static uint8_t ledger_void_problem(const money_ledger_shared_ledger *book, const money_ledger_void *voiding,
                                   ev_bytes reason, int64_t seconds) {
    const money_ledger_shared_record *record;
    if (!ledger_void_shape(voiding, reason, seconds)) return LEDGER_REASON_BAD_FIELD;
    record = money_ledger_shared_entry(book, voiding->entry);
    if (record == NULL) return LEDGER_REASON_UNKNOWN;
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return LEDGER_REASON_ALREADY_VOIDED;
    if ((voiding->flags & LEDGER_SHARED_FLAG_BEFORE_COUNT) == 0 &&
        money_ledger_shared_count_follows(book, ledger_line_after(book, voiding->entry))) {
        return LEDGER_REASON_BEFORE_COUNT;
    }
    if (book->n_voids >= LEDGER_SHARED_VOIDS_CAP) return LEDGER_REASON_FULL;
    if (ledger_text_free(book) < reason.len) return LEDGER_REASON_TEXTS_FULL;
    return LEDGER_VALID;
}

static bool ledger_emit_voided(ev_out *out, const money_ledger_void *voiding, uint32_t number, ev_bytes reason) {
    money_ledger_entry_voided voided = {.entry = voiding->entry, .voided_by = voiding->call.ticket.person,
                                        .number = (uint16_t)number, .flags = voiding->flags,
                                        .reason_bytes = (uint8_t)reason.len};
    unsigned char *tail = ledger_emit_money_ledger_entry_voided(out, &voided, reason.len);
    if (tail == NULL) return false;
    for (uint32_t place = 0; place < reason.len; place++) tail[place] = reason.bytes[place];
    ev_commit(out);
    return true;
}

void ledger_on_void(const ev_view *view, const ev_head *head, const money_ledger_void *event, ev_out *out) {
    const money_ledger_shared_ledger *book = ledger_read_ledger(view);
    ledger_request request = {.call = &event->call, .command = MONEY_LEDGER_COMMAND_VOID_ENTRY, .flags = event->flags,
                              .named = event->entry, .subject = event->entry};
    ledger_texts texts;
    uint8_t problem = LEDGER_REASON_BAD_FIELD;
    if (book == NULL || !ledger_call_holds(&event->call)) return;
    if (ledger_split(view, event->reason_bytes, 0, &texts)) {
        problem = ledger_void_problem(book, event, texts.first, ledger_seconds(head));
    }
    if (problem != LEDGER_VALID) {
        (void)ledger_refuse(out, &request, problem);
        return;
    }
    if (!ledger_emit_voided(out, event, book->n_voids + 1u, texts.first)) return;
    (void)ledger_answer(out, &request, event->entry);
}
