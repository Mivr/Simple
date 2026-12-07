#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

typedef struct view_cash_write_walk {
    uint32_t entry;
    uint32_t held;
    bool seen;
    bool more;
} view_cash_write_walk;

typedef struct view_cash_write_seek {
    uint32_t entry;
    money_ledger_shared_view *row;
    bool found;
} view_cash_write_seek;

typedef struct view_cash_write_after {
    uint32_t entry;
    uint32_t count;
    bool seen;
} view_cash_write_after;

static size_t view_cash_write_page(const view_cash_write_subject *subject, const money_ledger_shared_filter *filter,
                                   size_t skip, size_t *matched) {
    money_ledger_shared_page page = {.skip = skip, .cap = VIEW_CASH_WRITE_PAGE_LINES};
    size_t got = money_ledger_shared_lines(subject->ledger, filter, &page, subject->scratch->rows);
    *matched = page.matched;
    return got;
}

void view_cash_write_each_row(const view_cash_write_subject *subject, int32_t from_night, view_cash_write_visit visit,
                              void *context) {
    money_ledger_shared_filter filter = {.from_night = from_night, .to_night = MONEY_NIGHT_MAX, .with_counts = 1};
    size_t skip = 0;
    size_t matched = 0;
    size_t got = 0;
    do {
        got = view_cash_write_page(subject, &filter, skip, &matched);
        for (size_t index = 0; index < got; index++) {
            if (!visit(subject, &subject->scratch->rows[index], context)) return;
        }
        skip += got;
    } while (got > 0u && skip < matched);
}

static bool view_cash_write_seek_row(const view_cash_write_subject *subject, const money_ledger_shared_view *row,
                                     void *context) {
    view_cash_write_seek *seek = context;
    (void)subject;
    if (row->entry != seek->entry) return true;
    *seek->row = *row;
    seek->found = true;
    return false;
}

bool view_cash_write_entry_row(const view_cash_write_subject *subject, uint32_t entry, money_ledger_shared_view *row) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->ledger, entry);
    view_cash_write_seek seek = {.entry = entry, .row = row};
    if (record == NULL) return false;
    view_cash_write_each_row(subject, record->night, view_cash_write_seek_row, &seek);
    return seek.found;
}

static bool view_cash_write_after_row(const view_cash_write_subject *subject, const money_ledger_shared_view *row,
                                      void *context) {
    view_cash_write_after *after = context;
    (void)subject;
    if (row->entry == after->entry) after->seen = true;
    if (!after->seen || row->count == 0u) return true;
    after->count = row->count;
    return false;
}

uint32_t view_cash_write_first_count_after_entry(const view_cash_write_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->ledger, entry);
    view_cash_write_after after = {.entry = entry};
    if (record == NULL) return 0;
    view_cash_write_each_row(subject, record->night, view_cash_write_after_row, &after);
    return after.count;
}

uint32_t view_cash_write_first_count_after_night(const view_cash_write_subject *subject, int32_t night) {
    money_ledger_shared_range range = {.from_night = 0, .to_night = MONEY_NIGHT_MAX};
    money_ledger_shared_page page = {.skip = 0, .cap = 1};
    if (night >= MONEY_NIGHT_MAX) return 0;
    range.from_night = night + 1;
    if (money_ledger_shared_counts_between(subject->ledger, &range, &page, subject->scratch->counts) != 1u) return 0;
    return subject->scratch->counts[0].count;
}

static bool view_cash_write_walk_row(const view_cash_write_subject *subject, const money_ledger_shared_view *row,
                                     void *context) {
    view_cash_write_walk *walk = context;
    view_cash_write_scratch *scratch = subject->scratch;
    if (row->entry == walk->entry) walk->seen = true;
    if (row->count == 0u) return true;
    if (walk->held >= VIEW_CASH_WRITE_COUNTS_COMPARED) {
        walk->more = true;
        return false;
    }
    if (!money_ledger_shared_count_view_of(subject->ledger, row->count, &scratch->counts[walk->held])) return true;
    scratch->follows[walk->held] = walk->seen ? 1u : 0u;
    walk->held++;
    return true;
}

uint32_t view_cash_write_follow_counts(const view_cash_write_subject *subject, uint32_t entry, bool *more) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->ledger, entry);
    view_cash_write_walk walk = {.entry = entry};
    *more = false;
    if (record == NULL) return 0;
    view_cash_write_each_row(subject, record->night, view_cash_write_walk_row, &walk);
    *more = walk.more;
    return walk.held;
}
