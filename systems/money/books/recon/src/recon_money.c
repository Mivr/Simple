#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/src/recon_part.h"

bool recon_line_matched(const recon_matches *book, const recon_line *line) {
    if (book == NULL || line == NULL || line->known == 0) return false;
    if (line->line == 0 || line->line > RECON_LINES_CAP) return false;
    if (line->voided != 0) return true;
    if (line->has_euro == 0) return false;
    return book->line_allocated[line->line - 1u] == line->euro_cents && book->line_unbalanced[line->line - 1u] == 0;
}

static int64_t cash_signed(const money_ledger_shared_record *entry) {
    return entry->direction == LEDGER_SHARED_OUT ? -(int64_t)entry->amount_cents : (int64_t)entry->amount_cents;
}

bool recon_cash_matched(const recon_matches *book, const money_ledger_shared_ledger *ledger, uint32_t entry) {
    const money_ledger_shared_record *held = money_ledger_shared_entry(ledger, entry);
    if (book == NULL || held == NULL || entry > RECON_ENTRIES_CAP) return false;
    if ((held->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return true;
    return book->cash_allocated[entry - 1u] == cash_signed(held) && book->cash_unbalanced[entry - 1u] == 0;
}

static void open_entry(const recon_matches *book, const money_ledger_shared_ledger *ledger, uint32_t entry,
                       recon_open *report) {
    const money_ledger_shared_record *held = money_ledger_shared_entry(ledger, entry);
    if (held->direction != LEDGER_SHARED_OUT || eutime_month_first(held->night) != report->month_day) return;
    if (recon_cash_matched(book, ledger, entry)) return;
    if (report->entries == 0) report->first_entry = entry;
    report->entries++;
    report->entries_cents += held->amount_cents;
}

bool recon_open_cash(const recon_matches *book, const money_ledger_shared_ledger *ledger, int32_t month_day,
                     recon_open *report) {
    int32_t month = eutime_month_first(month_day);
    if (book == NULL || ledger == NULL || report == NULL || month == 0) return false;
    memset(report, 0, sizeof *report);
    report->month_day = month;
    for (uint32_t entry = 1; money_ledger_shared_entry(ledger, entry) != NULL; entry++) {
        open_entry(book, ledger, entry, report);
    }
    return true;
}

static bool magnitude_of(int64_t value, int64_t *magnitude) {
    if (value == INT64_MIN) return false;
    *magnitude = value < 0 ? -value : value;
    return true;
}

static bool open_ready(const recon_matches *book, const recon_line *line, const recon_open *report) {
    if (book == NULL || line == NULL || report == NULL) return false;
    return line->known != 0 && report->month_day != 0;
}

bool recon_open_line(const recon_matches *book, const recon_line *line, recon_open *report) {
    int64_t magnitude = 0, sum = 0;
    if (!open_ready(book, line, report)) return false;
    if (eutime_month_first(line->booked_day) != report->month_day || recon_line_matched(book, line)) return true;
    if (line->has_euro != 0 && !magnitude_of(line->euro_cents, &magnitude)) return false;
    if (!recon_add_checked(report->lines_cents, magnitude, &sum)) return false;
    report->lines_cents = sum;
    if (report->lines == 0) report->first_line = line->line;
    if (report->lines < UINT32_MAX) report->lines++;
    return true;
}

static bool filter_ok(recon_reason_filter filter) {
    if (filter.reason < BOOKS_REASON_FEE || filter.reason > BOOKS_REASON_MAX) return false;
    if (filter.reason != BOOKS_REASON_UNDOCUMENTED) return filter.undocumented == BOOKS_UNDOCUMENTED_ALL;
    return filter.undocumented <= BOOKS_UNDOCUMENTED_MAX;
}

static bool counts_for(const recon_matches *book, const recon_member *member, int32_t month) {
    const recon_match *match = recon_match_of(book, member->match);
    if (!recon_live(match) || (match->flags & RECON_MATCH_BALANCED) == 0) return false;
    return match->month_day == month;
}

static bool counted(const recon_member *member, recon_reason_filter filter) {
    if (member->kind != BOOKS_MEMBER_REASON || member->reason != filter.reason) return false;
    return filter.undocumented == BOOKS_UNDOCUMENTED_ALL || member->undocumented == filter.undocumented;
}

bool recon_reason_sum(const recon_matches *book, int32_t month_day, recon_reason_filter filter, int64_t *sum) {
    int32_t month = eutime_month_first(month_day);
    uint32_t used;
    int64_t total = 0;
    if (book == NULL || sum == NULL || month == 0 || !filter_ok(filter)) return false;
    used = recon_members_used(book);
    for (uint32_t position = 0; position < used; position++) {
        const recon_member *member = &book->members[position];
        if (!counted(member, filter) || !counts_for(book, member, month)) continue;
        if (!recon_add_checked(total, member->amount_cents, &total)) return false;
    }
    *sum = total;
    return true;
}
