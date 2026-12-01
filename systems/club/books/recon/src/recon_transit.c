#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/recon/src/recon_internal.h"

typedef struct {
    int64_t transfer;
    int64_t money;
    int32_t month;
    uint32_t money_members;
    bool explained_elsewhere;
} transit_view_t;

static void take_member(const recon_member_rec_t *member, transit_view_t *view) {
    if (recon_is_money(member->kind)) {
        view->money_members++;
        view->money += member->amount_cents;
    } else if (member->kind == RECON_REASON && member->reason == RECON_REASON_OWN_TRANSFER) {
        view->transfer += member->amount_cents;
    } else if (member->kind != RECON_REASON) {
        view->explained_elsewhere = true;
    }
}

static bool alone_transfer(const recon_slice_t *slice, uint32_t match, transit_view_t *view) {
    const recon_match_t *record = recon_match(slice, match);
    uint32_t index;
    if (!recon_live(record) || (record->flags & RECON_MATCH_BALANCED) == 0) return false;
    view->transfer = 0;
    view->money = 0;
    view->month = record->month_day;
    view->money_members = 0;
    view->explained_elsewhere = false;
    for (index = record->first; index != 0; index = recon_member_after(slice, index)) {
        take_member(&slice->members[index - 1u], view);
    }
    return view->money_members == 1 && view->transfer != 0 && !view->explained_elsewhere;
}

static bool near_month(int32_t month, int32_t centre) {
    return month == centre || month == eutime_month_next(centre) || month == eutime_month_first(centre - 1);
}

static bool paired(const recon_slice_t *slice, uint32_t match, const transit_view_t *view) {
    uint32_t used = recon_matches_used(slice), other, before = 0, opposite = 0;
    transit_view_t candidate;
    for (other = 1; other <= used; other++) {
        if (other == match || !near_month(slice->matches[other - 1u].month_day, view->month)) continue;
        if (!alone_transfer(slice, other, &candidate)) continue;
        if (candidate.transfer == view->transfer && other < match) before++;
        if (candidate.transfer == -view->transfer) opposite++;
    }
    return before < opposite;
}

bool recon_transit(const recon_slice_t *recon, const bankbook_slice_t *bankbook, const ledger_slice_t *ledger,
                   int32_t month_day, recon_transit_t *out) {
    int32_t month = eutime_month_first(month_day);
    uint32_t used, match;
    transit_view_t view;
    if (recon == NULL || bankbook == NULL || ledger == NULL || out == NULL || month == 0) return false;
    out->count = 0;
    out->reserved = 0;
    out->euro_cents = 0;
    used = recon_matches_used(recon);
    for (match = 1; match <= used; match++) {
        if (recon->matches[match - 1u].month_day != month || !alone_transfer(recon, match, &view)) continue;
        if (paired(recon, match, &view)) continue;
        out->count++;
        out->euro_cents += view.money;
    }
    return true;
}
