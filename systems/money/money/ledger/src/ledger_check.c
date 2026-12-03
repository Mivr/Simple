#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/money/ledger/src/ledger_glue.h"

enum { LEDGER_FIRST_PRINTABLE = 0x20, LEDGER_DELETE = 0x7F };

bool ledger_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

int64_t ledger_seconds(const ev_head *head) {
    if (!ev_time_known(head)) return 0;
    return head->time_us / LEDGER_US_PER_SECOND;
}

bool ledger_recorder_known(uint32_t person, int64_t seconds) {
    return person != 0u && seconds > 0;
}

bool ledger_night_recorded(int32_t night, int64_t seconds) {
    if (night < LEDGER_SHARED_NIGHT_MIN || night > LEDGER_SHARED_NIGHT_MAX) return false;
    return night <= eutime_night(seconds, LEDGER_UTC_OFFSET_S);
}

bool ledger_printable(ev_bytes text) {
    for (uint32_t place = 0; place < text.len; place++) {
        if (text.bytes[place] < LEDGER_FIRST_PRINTABLE || text.bytes[place] == LEDGER_DELETE) return false;
    }
    return true;
}

bool ledger_utf8(ev_bytes text) {
    uint32_t place = 0;
    while (place < text.len) {
        size_t length = json_utf8_seq_len(text.bytes + place, text.len - place);
        if (length == 0) return false;
        place += (uint32_t)length;
    }
    return true;
}

bool ledger_split(const ev_view *view, uint32_t first_bytes, uint32_t second_bytes, ledger_texts *texts) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    uint64_t wanted = (uint64_t)first_bytes + second_bytes;
    if (tail_bytes != wanted || (tail == NULL && tail_bytes != 0u)) return false;
    texts->first = (ev_bytes){.bytes = tail, .len = first_bytes};
    texts->second = (ev_bytes){.bytes = tail == NULL ? NULL : tail + first_bytes, .len = second_bytes};
    return true;
}

uint32_t ledger_text_free(const money_ledger_shared_ledger *book) {
    money_ledger_shared_space space;
    if (!money_ledger_shared_space_of(book, &space)) return 0;
    return space.text_free;
}

uint32_t ledger_line_after(const money_ledger_shared_ledger *book, uint32_t entry) {
    uint32_t entries = book->n_entries < LEDGER_SHARED_ENTRIES_CAP ? book->n_entries : LEDGER_SHARED_ENTRIES_CAP;
    uint32_t counts = book->n_counts < LEDGER_SHARED_COUNTS_CAP ? book->n_counts : LEDGER_SHARED_COUNTS_CAP;
    uint32_t slot = entries + counts;
    while (slot > 0) {
        slot--;
        if ((uint32_t)book->order[slot] + 1u == entry) return slot + 1u;
    }
    return 0;
}

static bool ledger_within_entry(int64_t difference) {
    return difference <= LEDGER_SHARED_ENTRY_MAX_CENTS && difference >= -(int64_t)LEDGER_SHARED_ENTRY_MAX_CENTS;
}

ledger_settlement ledger_settlement_of(const money_ledger_shared_ledger *book, int32_t counted_cents, uint8_t flags) {
    ledger_settlement settlement = {.difference = 0, .settles = false, .sized = false};
    int64_t balance = money_ledger_shared_balance(book);
    bool settle = (flags & LEDGER_SHARED_COUNT_SETTLE) != 0;
    settlement.difference = (int64_t)counted_cents - balance;
    settlement.settles = settle && settlement.difference != 0;
    settlement.sized = ledger_within_entry(settlement.difference);
    return settlement;
}
