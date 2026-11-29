#include "systems/club/staff/shifts/src/shifts_internal.h"

enum { SCAN_PAGE = 48, SCAN_SHORTEST_S = 86400 };

typedef struct {
    const cal_entry_t *got[SCAN_PAGE];
    size_t n;
} scan_page_t;

static uint64_t span_of(int64_t from_utc, int64_t to_utc) {
    return (uint64_t)to_utc - (uint64_t)from_utc;
}

static int64_t window_end(const cal_slice_t *cal, int64_t from_utc, int64_t to_utc, scan_page_t *page) {
    int64_t end = to_utc;
    for (;;) {
        page->n = cal_events_between(cal, from_utc, end, page->got, SCAN_PAGE);
        if (page->n < SCAN_PAGE || span_of(from_utc, end) <= SCAN_SHORTEST_S) return end;
        end = (int64_t)((uint64_t)from_utc + span_of(from_utc, end) / 2u);
    }
}

static bool visit_window(const scan_page_t *page, int64_t from_utc, int64_t to_utc, shifts_visit_fn visit,
                         void *ctx) {
    size_t i;
    for (i = 0; i < page->n && i < SCAN_PAGE; i++) {
        int64_t start = page->got[i]->core.start_utc;
        if (start >= from_utc && start < to_utc && !visit(ctx, page->got[i])) return false;
    }
    return true;
}

void shifts_scan(const cal_slice_t *cal, int64_t from_utc, int64_t to_utc, shifts_visit_fn visit, void *ctx) {
    scan_page_t page;
    int64_t at = from_utc;
    while (at < to_utc) {
        int64_t end = window_end(cal, at, to_utc, &page);
        if (!visit_window(&page, at, end, visit, ctx)) return;
        at = end;
    }
}
