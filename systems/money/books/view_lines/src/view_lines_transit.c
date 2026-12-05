#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_lines/src/view_lines_glue.h"

typedef struct {
    int64_t transfer;
    int32_t month;
    uint32_t money_members;
    bool explained_elsewhere;
    bool overflow;
} view_lines_transit;

static void view_lines_take_member(const recon_member *member, view_lines_transit *seen) {
    if (member->kind == BOOKS_MEMBER_LINE || member->kind == BOOKS_MEMBER_CASH) {
        seen->money_members++;
    } else if (member->kind == BOOKS_MEMBER_REASON && member->reason == BOOKS_REASON_OWN_TRANSFER) {
        int64_t sum = view_lines_sum(seen->transfer, member->amount_cents);
        seen->overflow = seen->overflow || sum != seen->transfer + member->amount_cents;
        seen->transfer = sum;
    } else if (member->kind != BOOKS_MEMBER_REASON) {
        seen->explained_elsewhere = true;
    }
}

static bool view_lines_alone_transfer(const recon_matches *book, uint32_t match, view_lines_transit *seen) {
    const recon_member *members[VIEW_LINES_MEMBERS_WALKED];
    const recon_match *record = recon_match_of(book, match);
    size_t count;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0u) return false;
    if ((record->flags & RECON_MATCH_BALANCED) == 0u) return false;
    *seen = (view_lines_transit){.month = record->month_day};
    count = recon_members_of(book, match, members, VIEW_LINES_MEMBERS_WALKED);
    for (size_t place = 0; place < count; place++) view_lines_take_member(members[place], seen);
    if (seen->overflow || seen->transfer == INT64_MIN) return false;
    return seen->money_members == 1u && seen->transfer != 0 && !seen->explained_elsewhere;
}

static bool view_lines_near_month(int32_t month, int32_t centre) {
    if (centre == INT32_MIN) return month == centre;
    return month == centre || month == eutime_month_next(centre) || month == eutime_month_first(centre - 1);
}

static bool view_lines_paired(const recon_matches *book, uint32_t match, const view_lines_transit *seen) {
    uint32_t used = book->n_matches < RECON_MATCHES_CAP ? book->n_matches : RECON_MATCHES_CAP;
    uint32_t before = 0;
    uint32_t opposite = 0;
    view_lines_transit candidate;
    for (uint32_t other = 1; other <= used; other++) {
        if (other == match || !view_lines_near_month(book->matches[other - 1u].month_day, seen->month)) continue;
        if (!view_lines_alone_transfer(book, other, &candidate)) continue;
        if (candidate.transfer == seen->transfer && other < match) before++;
        if (candidate.transfer == -seen->transfer) opposite++;
    }
    return before < opposite;
}

bool view_lines_in_transit(const recon_matches *matches, uint32_t match) {
    view_lines_transit seen;
    if (!view_lines_alone_transfer(matches, match, &seen)) return false;
    return !view_lines_paired(matches, match, &seen);
}
