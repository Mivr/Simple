#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_match.h"

typedef struct {
    int64_t transfer;
    int32_t month;
    uint32_t money_members;
    bool explained_elsewhere;
} booktool_transit_t;

static void take_member(const recon_member_rec_t *member, booktool_transit_t *view) {
    if (booktool_is_money(member->kind)) {
        view->money_members++;
    } else if (member->kind == RECON_REASON && member->reason == RECON_REASON_OWN_TRANSFER) {
        view->transfer += member->amount_cents;
    } else if (member->kind != RECON_REASON) {
        view->explained_elsewhere = true;
    }
}

static bool alone_transfer(const recon_slice_t *slice, uint32_t match, booktool_transit_t *view) {
    const recon_match_t *record = recon_match(slice, match);
    uint32_t index, walked = 0;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0) return false;
    if ((record->flags & RECON_MATCH_BALANCED) == 0) return false;
    view->transfer = 0;
    view->month = record->month_day;
    view->money_members = 0;
    view->explained_elsewhere = false;
    for (index = record->first; index != 0 && index <= RECON_MEMBERS_CAP && walked < RECON_MATCH_MEMBERS_MAX;
         index = slice->members[index - 1u].next) {
        take_member(&slice->members[index - 1u], view);
        walked++;
    }
    return view->money_members == 1 && view->transfer != 0 && !view->explained_elsewhere;
}

static bool near_month(int32_t month, int32_t centre) {
    return month == centre || month == eutime_month_next(centre) || month == eutime_month_first(centre - 1);
}

static bool paired(const recon_slice_t *slice, uint32_t match, const booktool_transit_t *view) {
    uint32_t used = slice->n_matches < RECON_MATCHES_CAP ? slice->n_matches : RECON_MATCHES_CAP;
    uint32_t other, before = 0, opposite = 0;
    booktool_transit_t candidate;
    for (other = 1; other <= used; other++) {
        if (other == match || !near_month(slice->matches[other - 1u].month_day, view->month)) continue;
        if (!alone_transfer(slice, other, &candidate)) continue;
        if (candidate.transfer == view->transfer && other < match) before++;
        if (candidate.transfer == -view->transfer) opposite++;
    }
    return before < opposite;
}

bool booktool_in_transit(const booktool_run_t *run, uint32_t match) {
    booktool_transit_t view;
    if (run->recon == NULL || !alone_transfer(run->recon, match, &view)) return false;
    return !paired(run->recon, match, &view);
}
