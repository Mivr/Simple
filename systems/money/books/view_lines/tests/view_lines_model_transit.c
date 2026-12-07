#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_lines/tests/view_lines_model.h"

enum { WALK = 32 };

typedef struct shape {
    int64_t transfer;
    int32_t month;
    uint32_t money;
    bool elsewhere;
    bool overflow;
} shape;

static void take(const recon_member *member, shape *found) {
    if (member->kind == BOOKS_MEMBER_LINE || member->kind == BOOKS_MEMBER_CASH) {
        found->money++;
    } else if (member->kind == BOOKS_MEMBER_REASON && member->reason == BOOKS_REASON_OWN_TRANSFER) {
        found->overflow = found->overflow || __builtin_add_overflow(found->transfer, member->amount_cents, &found->transfer);
    } else if (member->kind != BOOKS_MEMBER_REASON) {
        found->elsewhere = true;
    }
}

static void walk(const recon_matches *book, const recon_match *record, shape *found) {
    uint32_t members = book->n_members < RECON_MEMBERS_CAP ? book->n_members : RECON_MEMBERS_CAP;
    uint32_t index = record->first;
    for (int walked = 0; index != 0u && walked < WALK && index <= members; walked++) {
        const recon_member *member = &book->members[index - 1u];
        take(member, found);
        index = member->next > index && member->next <= members ? member->next : 0u;
    }
}

static bool alone(const recon_matches *book, uint32_t match, shape *found) {
    uint32_t matches = book->n_matches < RECON_MATCHES_CAP ? book->n_matches : RECON_MATCHES_CAP;
    const recon_match *record;
    if (match == 0u || match > matches) return false;
    record = &book->matches[match - 1u];
    if ((record->flags & RECON_MATCH_DISSOLVED) != 0u || (record->flags & RECON_MATCH_BALANCED) == 0u) return false;
    *found = (shape){.month = record->month_day};
    walk(book, record, found);
    if (found->overflow || found->transfer == INT64_MIN) return false;
    return found->money == 1u && found->transfer != 0 && !found->elsewhere;
}

static bool near(int32_t month, int32_t centre) {
    if (centre == INT32_MIN) return month == centre;
    return month == centre || month == eutime_month_next(centre) || month == eutime_month_first(centre - 1);
}

bool model_in_transit(const recon_matches *book, uint32_t match) {
    shape mine;
    shape other;
    uint32_t matches = book->n_matches < RECON_MATCHES_CAP ? book->n_matches : RECON_MATCHES_CAP;
    uint32_t before = 0;
    uint32_t opposite = 0;
    if (!alone(book, match, &mine)) return false;
    for (uint32_t number = 1; number <= matches; number++) {
        if (number == match || !near(book->matches[number - 1u].month_day, mine.month) || !alone(book, number, &other)) continue;
        if (other.transfer == mine.transfer && number < match) before++;
        if (other.transfer == -mine.transfer) opposite++;
    }
    return !(before < opposite);
}
