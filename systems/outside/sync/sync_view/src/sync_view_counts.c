#include <stdint.h>

#include "systems/outside/sync/sync_view/src/sync_view_glue.h"

static uint32_t sync_view_sum(uint32_t first, uint32_t second) {
    return first > UINT32_MAX - second ? UINT32_MAX : first + second;
}

static sync_view_counts sync_view_pos_counts(const outside_money_money *money) {
    sync_view_counts counts = {0, 0};
    sync_view_counts categories = {0, 0};
    outside_money_change_counts(money, &counts.waiting, &counts.failed);
    outside_money_category_change_counts(money, &categories.waiting, &categories.failed);
    return (sync_view_counts){.waiting = sync_view_sum(counts.waiting, categories.waiting),
                              .failed = sync_view_sum(counts.failed, categories.failed)};
}

static sync_view_counts sync_view_website_counts(const outside_venue_venue *venue) {
    outside_venue_tally tally;
    outside_venue_counts(venue, &tally);
    return (sync_view_counts){.waiting = tally.waiting, .failed = tally.failed};
}

sync_view_counts sync_view_counts_of(const sync_view_subject *subject, unsigned adapter) {
    if (adapter == OUTSIDE_STATUS_ICASH) return sync_view_pos_counts(subject->money);
    if (adapter == OUTSIDE_STATUS_D1) return sync_view_website_counts(subject->venue);
    return (sync_view_counts){0, 0};
}
