#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/recon/src/recon_internal.h"

bool recon_line_matched(const recon_slice_t *recon, const bankbook_slice_t *bankbook, uint32_t line) {
    const bankbook_line_t *held = bankbook_line(bankbook, line);
    int64_t euro = 0;
    if (recon == NULL || held == NULL || line > BANKBOOK_LINES_CAP) return false;
    if (held->void_reason != 0) return true;
    if (!bankbook_line_euro(bankbook, line, &euro)) return false;
    return recon->line_allocated[line - 1u] == euro && recon->line_unbalanced[line - 1u] == 0;
}

static int64_t cash_signed(const ledger_record_t *entry) {
    return entry->direction == LEDGER_OUT ? -(int64_t)entry->amount_cents : (int64_t)entry->amount_cents;
}

bool recon_cash_matched(const recon_slice_t *recon, const ledger_slice_t *ledger, uint32_t entry) {
    const ledger_record_t *held = ledger_entry(ledger, entry);
    if (recon == NULL || held == NULL) return false;
    if ((held->flags & LEDGER_FLAG_VOIDED) != 0) return true;
    return recon->cash_allocated[entry - 1u] == cash_signed(held) && recon->cash_unbalanced[entry - 1u] == 0;
}

static void open_line(const recon_slice_t *recon, const bankbook_slice_t *bankbook, uint32_t line,
                      recon_open_t *out) {
    int64_t euro = 0;
    if (recon_line_matched(recon, bankbook, line)) return;
    if (out->lines == 0) out->first_line = line;
    out->lines++;
    if (bankbook_line_euro(bankbook, line, &euro)) out->lines_cents += euro < 0 ? -euro : euro;
}

static void open_lines(const recon_slice_t *recon, const bankbook_slice_t *bankbook, int32_t month,
                       recon_open_t *out) {
    uint32_t line;
    const bankbook_line_t *held;
    for (line = 1; (held = bankbook_line(bankbook, line)) != NULL; line++) {
        if (eutime_month_first(held->booked_day) == month) open_line(recon, bankbook, line, out);
    }
}

static void open_entries(const recon_slice_t *recon, const ledger_slice_t *ledger, int32_t month,
                         recon_open_t *out) {
    uint32_t entry;
    const ledger_record_t *held;
    for (entry = 1; (held = ledger_entry(ledger, entry)) != NULL; entry++) {
        if (held->direction != LEDGER_OUT || eutime_month_first(held->night) != month) continue;
        if (recon_cash_matched(recon, ledger, entry)) continue;
        if (out->entries == 0) out->first_entry = entry;
        out->entries++;
        out->entries_cents += held->amount_cents;
    }
}

bool recon_month_open_money(const recon_slice_t *recon, const bankbook_slice_t *bankbook, const ledger_slice_t *ledger,
                            int32_t month_day, recon_open_t *out) {
    int32_t month = eutime_month_first(month_day);
    if (recon == NULL || bankbook == NULL || ledger == NULL || out == NULL || month == 0) return false;
    memset(out, 0, sizeof *out);
    open_lines(recon, bankbook, month, out);
    open_entries(recon, ledger, month, out);
    return true;
}

static bool reason_filter_ok(uint8_t reason, uint8_t undocumented) {
    if (reason < RECON_REASON_FEE || reason > RECON_REASON_COUNT_DIFFERENCE) return false;
    if (reason != RECON_REASON_UNDOCUMENTED) return undocumented == RECON_UNDOCUMENTED_ALL;
    return undocumented <= RECON_UNDOCUMENTED_OTHER;
}

static bool counts_for(const recon_slice_t *recon, const recon_member_rec_t *member, int32_t month) {
    const recon_match_t *match = recon_match(recon, member->match);
    if (!recon_live(match) || (match->flags & RECON_MATCH_BALANCED) == 0) return false;
    return match->month_day == month;
}

bool recon_reason_sum(const recon_slice_t *recon, int32_t month_day, uint8_t reason, uint8_t undocumented,
                      int64_t *sum) {
    int32_t month = eutime_month_first(month_day);
    uint32_t used, position;
    if (recon == NULL || sum == NULL || month == 0 || !reason_filter_ok(reason, undocumented)) return false;
    *sum = 0;
    used = recon_members_used(recon);
    for (position = 0; position < used; position++) {
        const recon_member_rec_t *member = &recon->members[position];
        if (member->kind != RECON_REASON || member->reason != reason) continue;
        if (undocumented != RECON_UNDOCUMENTED_ALL && member->undocumented != undocumented) continue;
        if (counts_for(recon, member, month)) *sum += member->amount_cents;
    }
    return true;
}
