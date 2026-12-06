#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/src/recon_part.h"

typedef struct transit_view {
    int64_t transfer;
    int64_t money;
    int32_t month;
    uint32_t money_members;
    bool explained_elsewhere;
    bool overflow;
} transit_view;

static void take_member(const recon_member *member, transit_view *seen) {
    if (recon_is_money(member->kind)) {
        seen->money_members++;
        seen->overflow = seen->overflow || !recon_add_checked(seen->money, member->amount_cents, &seen->money);
    } else if (member->kind == BOOKS_MEMBER_REASON && member->reason == BOOKS_REASON_OWN_TRANSFER) {
        seen->overflow = seen->overflow || !recon_add_checked(seen->transfer, member->amount_cents, &seen->transfer);
    } else if (member->kind != BOOKS_MEMBER_REASON) {
        seen->explained_elsewhere = true;
    }
}

static bool alone_transfer(const recon_matches *book, uint32_t match, transit_view *seen) {
    const recon_match *record = recon_match_of(book, match);
    if (!recon_live(record) || (record->flags & RECON_MATCH_BALANCED) == 0) return false;
    *seen = (transit_view){.month = record->month_day};
    for (uint32_t index = record->first; index != 0; index = recon_member_after(book, index)) {
        if (index > recon_members_used(book)) break;
        take_member(&book->members[index - 1u], seen);
    }
    if (seen->overflow || seen->transfer == INT64_MIN) return false;
    return seen->money_members == 1 && seen->transfer != 0 && !seen->explained_elsewhere;
}

static bool near_month(int32_t month, int32_t centre) {
    if (centre == INT32_MIN) return month == centre;
    return month == centre || month == eutime_month_next(centre) || month == eutime_month_first(centre - 1);
}

static bool paired(const recon_matches *book, uint32_t match, const transit_view *seen) {
    uint32_t used = recon_matches_used(book), before = 0, opposite = 0;
    transit_view candidate;
    for (uint32_t other = 1; other <= used; other++) {
        if (other == match || !near_month(book->matches[other - 1u].month_day, seen->month)) continue;
        if (!alone_transfer(book, other, &candidate)) continue;
        if (candidate.transfer == seen->transfer && other < match) before++;
        if (candidate.transfer == -seen->transfer) opposite++;
    }
    return before < opposite;
}

static bool in_transit_seen(const recon_matches *book, uint32_t match, transit_view *seen) {
    return alone_transfer(book, match, seen) && !paired(book, match, seen);
}

bool recon_match_in_transit(const recon_matches *book, uint32_t match) {
    transit_view seen;
    if (book == NULL) return false;
    return in_transit_seen(book, match, &seen);
}

bool recon_transit(const recon_matches *book, int32_t month_day, recon_in_transit *report) {
    int32_t month = eutime_month_first(month_day);
    recon_in_transit found = {0, 0, 0};
    transit_view seen;
    if (book == NULL || report == NULL || month == 0) return false;
    for (uint32_t match = 1; match <= recon_matches_used(book); match++) {
        if (book->matches[match - 1u].month_day != month || !in_transit_seen(book, match, &seen)) continue;
        if (!recon_add_checked(found.euro_cents, seen.money, &found.euro_cents)) return false;
        found.count++;
    }
    *report = found;
    return true;
}
