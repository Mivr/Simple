#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

enum { MS_PER_S = 1000 };

uint16_t d1_parse_one_more(uint16_t count) { return count == UINT16_MAX ? count : (uint16_t)(count + 1); }

bool d1_parse_issue(d1_parse_walker *walker, int put, const void *fixed, core_str_t tail) {
    d1_parse_slice *slice = &walker->slice;
    if (walker->envelope.stopped) return false;
    if (slice->issued < UINT32_MAX) slice->issued++;
    if (!slice->live) return true;
    if (d1_parse_put(slice->out, put, fixed, tail)) return true;
    slice->emit_failed = true;
    walker->envelope.stopped = true;
    return false;
}

static bool row_valid(const d1_parse_walker *walker, uint32_t need) {
    const d1_parse_row *row = &walker->row;
    return (row->seen & walker->columns) == walker->columns && (row->good & need) == need && (row->bad & need) == 0;
}

static void track_order(d1_parse_walker *walker) {
    d1_parse_page *page = &walker->page;
    page->last_good = d1_parse_column_ok(walker, D1_PARSE_COL_ID);
    if (!page->last_good) return;
    if (page->has_prev && memcmp(walker->row.ident, page->prev, D1_ID_BYTES) <= 0) page->flags &= (uint8_t)~D1_PAGE_GAPS_OK;
    memcpy(page->prev, walker->row.ident, D1_ID_BYTES);
    memcpy(page->last_row, walker->row.ident, D1_ID_BYTES);
    page->has_prev = true;
}

static void mark_issued(d1_parse_walker *walker, int put) {
    d1_parse_page *page = &walker->page;
    calendar_drop_event_gap gap;
    if ((page->flags & D1_PAGE_GAPS_OK) != 0) {
        memset(&gap, 0, sizeof gap);
        if ((page->flags & D1_PAGE_ISSUED_ANY) != 0) memcpy(gap.after, page->after_issued, D1_ID_BYTES);
        else gap.bounds = CALENDAR_GAP_FROM_LOWEST;
        memcpy(gap.before, walker->row.ident, D1_ID_BYTES);
        if (!d1_parse_issue(walker, put, &gap, (core_str_t){NULL, 0})) return;
    }
    memcpy(page->after_issued, walker->row.ident, D1_ID_BYTES);
    page->flags |= D1_PAGE_ISSUED_ANY;
}

bool d1_parse_sweep_end(d1_parse_walker *walker, int put, uint8_t *verdict) {
    d1_parse_page *page = &walker->page;
    calendar_drop_event_gap gap;
    if ((page->flags & D1_PAGE_GAPS_OK) == 0) return true;
    memset(&gap, 0, sizeof gap);
    if ((page->flags & D1_PAGE_ISSUED_ANY) != 0) {
        memcpy(gap.after, page->after_issued, D1_ID_BYTES);
        gap.bounds = CALENDAR_GAP_TO_HIGHEST;
    } else if ((page->flags & D1_PAGE_EMPTY_OK) != 0) {
        gap.bounds = CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST;
    } else {
        *verdict = D1_DONE_EMPTY_REFUSED;
        return true;
    }
    return d1_parse_issue(walker, put, &gap, (core_str_t){NULL, 0});
}

static bool issue_event_texts(d1_parse_walker *walker, int64_t start_utc) {
    const d1_parse_row *row = &walker->row;
    calendar_put_name text;
    char slug[D1_PARSE_NAME_MAX];
    int32_t day = eutime_local_day(start_utc, D1_PARSE_UTC_OFFSET_S);
    memset(&text, 0, sizeof text);
    memcpy(text.event_id, row->ident, D1_ID_BYTES);
    text.text_bytes = row->name_len;
    if (!d1_parse_issue(walker, D1_PARSE_PUT_NAME, &text, (core_str_t){row->name, text.text_bytes})) return false;
    text.text_bytes = (uint16_t)d1_parse_slug_join(row, day, slug);
    return d1_parse_issue(walker, D1_PARSE_PUT_SLUG, &text, (core_str_t){slug, text.text_bytes});
}

static bool issue_event(d1_parse_walker *walker) {
    const d1_parse_row *row = &walker->row;
    calendar_put_event core;
    calendar_put_event_series series;
    memset(&core, 0, sizeof core);
    memcpy(core.event_id, row->ident, D1_ID_BYTES);
    core.start_utc = row->starts_ms / MS_PER_S;
    core.end_utc = row->ends_ms / MS_PER_S;
    core.brand = row->brand;
    core.extra_brands = row->extra;
    core.status = row->status;
    core.kind = row->kind;
    core.flags = row->flags;
    if (!d1_parse_issue(walker, D1_PARSE_PUT_EVENT, &core, (core_str_t){NULL, 0})) return false;
    if (!issue_event_texts(walker, core.start_utc)) return false;
    memcpy(series.event_id, row->ident, D1_ID_BYTES);
    memcpy(series.series_id, row->series, D1_ID_BYTES);
    return d1_parse_issue(walker, D1_PARSE_PUT_EVENT_SERIES, &series, (core_str_t){NULL, 0});
}

static void event_end(d1_parse_walker *walker) {
    track_order(walker);
    if (!row_valid(walker, walker->columns) || walker->row.ends_ms < walker->row.starts_ms) {
        walker->page.skipped = d1_parse_one_more(walker->page.skipped);
        return;
    }
    if (issue_event(walker)) mark_issued(walker, D1_PARSE_PUT_EVENT_GAP);
}

static void series_end(d1_parse_walker *walker) {
    calendar_put_series series;
    track_order(walker);
    if (!row_valid(walker, walker->columns)) {
        walker->page.skipped = d1_parse_one_more(walker->page.skipped);
        return;
    }
    memset(&series, 0, sizeof series);
    memcpy(series.series_id, walker->row.ident, D1_ID_BYTES);
    series.name_bytes = walker->row.name_len;
    if (d1_parse_issue(walker, D1_PARSE_PUT_SERIES, &series, (core_str_t){walker->row.name, series.name_bytes})) {
        mark_issued(walker, D1_PARSE_PUT_SERIES_GAP);
    }
}

static bool id_known(const d1_parse_page *page, const uint8_t ident[D1_ID_BYTES]) {
    for (size_t index = 0; index < page->id_count && index < D1_PARSE_MISSING_PAGE; index++) {
        if (memcmp(page->ids[index], ident, D1_ID_BYTES) == 0) return true;
    }
    return false;
}

static void missing_end(d1_parse_walker *walker) {
    d1_parse_page *page = &walker->page;
    d1_arg_missing arg;
    memcpy(&arg, walker->arg, sizeof arg);
    if (!d1_parse_column_ok(walker, D1_PARSE_COL_ID)) return;
    if (!arg.from_lowest && memcmp(walker->row.ident, arg.after, D1_ID_BYTES) <= 0) return;
    if (memcmp(walker->row.ident, arg.upto, D1_ID_BYTES) > 0 || id_known(page, walker->row.ident)) return;
    if (page->id_count >= D1_PARSE_MISSING_PAGE) {
        page->ids_over = true;
        return;
    }
    memcpy(page->ids[page->id_count++], walker->row.ident, D1_ID_BYTES);
}

bool d1_parse_drops(d1_parse_walker *walker) {
    reservations_removal drop;
    for (size_t index = 0; index < walker->page.id_count && index < D1_PARSE_MISSING_PAGE; index++) {
        memcpy(drop.reservation, walker->page.ids[index], D1_ID_BYTES);
        if (!d1_parse_issue(walker, D1_PARSE_PUT_DROP, &drop, (core_str_t){NULL, 0})) return false;
    }
    return true;
}

void d1_parse_row_end(d1_parse_walker *walker) {
    walker->page.rows = d1_parse_one_more(walker->page.rows);
    if (walker->family == D1_PARSE_EVENT) event_end(walker);
    if (walker->family == D1_PARSE_SERIES) series_end(walker);
    if (walker->family == D1_PARSE_RESV) d1_parse_resv_end(walker);
    if (walker->family == D1_PARSE_MISSING) missing_end(walker);
}

void d1_parse_row_other(d1_parse_walker *walker) {
    walker->page.rows = d1_parse_one_more(walker->page.rows);
    if (walker->family == D1_PARSE_MISSING) return;
    if (walker->operation == D1_OP_RESV_CHANGED) walker->envelope.stopped = true;
    walker->page.skipped = d1_parse_one_more(walker->page.skipped);
    walker->page.last_good = false;
}
