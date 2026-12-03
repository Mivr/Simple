#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/ledger/src/ledger_glue.h"

static money_answered_cash_write ledger_answered(const ledger_request *request, uint8_t outcome, uint8_t reason) {
    money_answered_cash_write answered = {.call = *request->call, .subject = request->subject,
                                          .replaces = request->replaces, .night = request->night,
                                          .counted_cents = request->counted_cents, .outcome = outcome,
                                          .reason = reason, .flags = request->flags};
    return answered;
}

bool ledger_refuse(ev_out *out, const ledger_request *request, uint8_t reason) {
    money_ledger_rejected rejected = {.subject = request->named, .night = request->night,
                                      .command = request->command, .reason = reason};
    money_answered_cash_write answered = ledger_answered(request, MONEY_WRITE_REFUSED, reason);
    if (!ledger_emit_money_ledger_rejected(out, &rejected)) return false;
    return ledger_emit_money_answered_cash_write(out, &answered);
}

bool ledger_answer(ev_out *out, const ledger_request *request, uint32_t subject) {
    money_answered_cash_write answered = ledger_answered(request, MONEY_WRITE_CHANGED, 0);
    answered.subject = subject;
    return ledger_emit_money_answered_cash_write(out, &answered);
}

static void ledger_copy(unsigned char *place, ev_bytes text) {
    if (text.len > 0u) memcpy(place, text.bytes, text.len);
}

bool ledger_emit_entry(ev_out *out, const money_ledger_entry_added *entry, const ledger_texts *texts) {
    uint32_t tail_bytes = (uint32_t)entry->counterparty_bytes + entry->note_bytes;
    unsigned char *tail = ledger_emit_money_ledger_entry_added(out, entry, tail_bytes);
    if (tail == NULL) return false;
    if (texts != NULL) {
        ledger_copy(tail, (ev_bytes){.bytes = texts->first.bytes, .len = entry->counterparty_bytes});
        ledger_copy(tail + entry->counterparty_bytes, (ev_bytes){.bytes = texts->second.bytes, .len = entry->note_bytes});
    }
    ev_commit(out);
    return true;
}
