#include <stdbool.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

typedef struct scan_page {
    const money_venue_event *got[MONEY_VENUE_SCAN_PAGE];
    size_t count;
} scan_page;

static uint64_t span_of(const money_venue_span *span) {
    if (span->to_utc <= span->from_utc) return 0;
    if (span->from_utc >= 0 || span->to_utc < 0) return (uint64_t)(span->to_utc - span->from_utc);
    return (uint64_t)span->to_utc + (uint64_t)(-(span->from_utc + 1)) + 1u;
}

static int64_t window_end(const money_venue_calendar *calendar, money_venue_span window, scan_page *page) {
    for (;;) {
        page->count = money_venue_calendar_between(calendar, &window, page->got, MONEY_VENUE_SCAN_PAGE);
        if (page->count < MONEY_VENUE_SCAN_PAGE || span_of(&window) <= MONEY_VENUE_SCAN_SHORTEST_S) return window.to_utc;
        window.to_utc = window.from_utc + (int64_t)(span_of(&window) / 2u);
    }
}

static bool visit_window(const scan_page *page, const money_venue_span *window, money_venue_shifts_visit_fn visit,
                         void *context) {
    for (size_t index = 0; index < page->count && index < MONEY_VENUE_SCAN_PAGE; index++) {
        int64_t start = page->got[index]->core.start_utc;
        if (start >= window->from_utc && start < window->to_utc && !visit(context, page->got[index])) return false;
    }
    return true;
}

void money_venue_shifts_scan(const money_venue_calendar *calendar, const money_venue_span *span, money_venue_shifts_visit_fn visit,
                 void *context) {
    scan_page page;
    money_venue_span window = {.from_utc = span->from_utc, .to_utc = span->to_utc};
    while (window.from_utc < span->to_utc) {
        window.to_utc = span->to_utc;
        window.to_utc = window_end(calendar, window, &page);
        if (!visit_window(&page, &window, visit, context)) return;
        window.from_utc = window.to_utc;
    }
}
