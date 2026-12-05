#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/recon/tests/recon_world.h"

static int64_t money_of(const recon_matches *book, uint32_t match) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = recon_members_of(book, match, members, RECON_MATCH_MEMBERS_MAX);
    int64_t sum = 0;
    for (size_t place = 0; place < count; place++) {
        bool money = members[place]->kind == BOOKS_MEMBER_LINE || members[place]->kind == BOOKS_MEMBER_CASH;
        if (money) sum += members[place]->amount_cents;
    }
    return sum;
}

static bool month_agrees(const recon_matches *book, int32_t month) {
    recon_in_transit report = {0, 0, 0};
    uint32_t count = 0;
    int64_t sum = 0;
    if (!recon_transit(book, month, &report)) return true;
    for (uint32_t match = 1; match <= book->n_matches && match <= RECON_MATCHES_CAP; match++) {
        if (book->matches[match - 1u].month_day != month || !recon_match_in_transit(book, match)) continue;
        count++;
        sum += money_of(book, match);
    }
    return report.count == count && report.euro_cents == sum;
}

bool world_transit_agrees(void) {
    const recon_matches *book = world_book();
    for (uint32_t match = 1; match <= book->n_matches && match <= RECON_MATCHES_CAP; match++) {
        if (!month_agrees(book, book->matches[match - 1u].month_day)) return false;
    }
    return !recon_match_in_transit(NULL, 1) && !recon_match_in_transit(book, 0) && !recon_match_in_transit(book, RECON_MATCHES_CAP + 1u);
}
