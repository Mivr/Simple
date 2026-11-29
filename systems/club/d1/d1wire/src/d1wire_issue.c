#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum { MS_PER_S = 1000 };

static const ev_type_t *type_row(uint16_t type) {
    for (size_t pos = 0; pos < cal_n_types; pos++) {
        if (cal_types[pos].id == type) return &cal_types[pos];
    }
    for (size_t pos = 0; pos < resv_n_types; pos++) {
        if (resv_types[pos].id == type) return &resv_types[pos];
    }
    return NULL;
}

bool d1_command(const club_commands_t *out, uint16_t type, const void *payload, size_t count) {
    ev_t command;
    const ev_type_t *row = type_row(type);
    memset(&command, 0, sizeof command);
    if (row == NULL || !ev_put(&command, row, payload, count)) return false;
    return out->command(out->ctx, &command);
}

uint16_t d1_one_more(uint16_t count) { return count == UINT16_MAX ? count : (uint16_t)(count + 1); }

bool d1_issue(d1_walk_t *walk, uint16_t type, const void *payload, size_t count) {
    if (walk->stopped) return false;
    if (!d1_command(walk->out, type, payload, count)) walk->stopped = true;
    return !walk->stopped;
}

static bool row_valid(const d1_walk_t *walk, uint32_t need) {
    const d1_row_t *row = &walk->row;
    return (row->seen & walk->columns) == walk->columns && (row->good & need) == need && (row->bad & need) == 0;
}

static void track_order(d1_walk_t *walk) {
    walk->last_good = d1_column_ok(walk, D1_COL_ID);
    if (!walk->last_good) return;
    if (walk->has_prev && memcmp(walk->row.ident, walk->prev, D1_ID_BYTES) <= 0) {
        walk->flags = (uint8_t)(walk->flags & ~D1_PAGE_GAPS_OK);
    }
    memcpy(walk->prev, walk->row.ident, D1_ID_BYTES);
    memcpy(walk->last_row, walk->row.ident, D1_ID_BYTES);
    walk->has_prev = true;
}

static void mark_issued(d1_walk_t *walk, uint16_t gap_type) {
    cal_gap_t gap;
    if ((walk->flags & D1_PAGE_GAPS_OK) != 0) {
        memset(&gap, 0, sizeof gap);
        if ((walk->flags & D1_PAGE_ISSUED_ANY) != 0) memcpy(gap.after, walk->after_issued, D1_ID_BYTES);
        else gap.bounds = CAL_GAP_FROM_LOWEST;
        memcpy(gap.before, walk->row.ident, D1_ID_BYTES);
        if (!d1_issue(walk, gap_type, &gap, sizeof gap)) return;
    }
    memcpy(walk->after_issued, walk->row.ident, D1_ID_BYTES);
    walk->flags |= D1_PAGE_ISSUED_ANY;
}

bool d1_sweep_end(d1_walk_t *walk, uint16_t gap_type, uint8_t *verdict) {
    cal_gap_t gap;
    if ((walk->flags & D1_PAGE_GAPS_OK) == 0) return true;
    memset(&gap, 0, sizeof gap);
    if ((walk->flags & D1_PAGE_ISSUED_ANY) != 0) {
        memcpy(gap.after, walk->after_issued, D1_ID_BYTES);
        gap.bounds = CAL_GAP_TO_HIGHEST;
    } else if ((walk->flags & D1_PAGE_EMPTY_OK) != 0) {
        gap.bounds = CAL_GAP_FROM_LOWEST | CAL_GAP_TO_HIGHEST;
    } else {
        *verdict = D1_DONE_EMPTY_REFUSED;
        return true;
    }
    return d1_issue(walk, gap_type, &gap, sizeof gap);
}

static bool issue_event_texts(d1_walk_t *walk, int64_t start_utc) {
    const d1_row_t *row = &walk->row;
    cal_event_text_t text;
    int32_t day = eutime_local_day(start_utc, CLUB_UTC_OFFSET_S);
    memset(&text, 0, sizeof text);
    memcpy(text.id, row->ident, D1_ID_BYTES);
    memcpy(text.text, row->name, row->name_len);
    if (!d1_issue(walk, CAL_PUT_NAME, &text, sizeof text)) return false;
    (void)d1_slug_join(row->slug_body, row->slug_len, row->slug_fits, day, text.text);
    return d1_issue(walk, CAL_PUT_SLUG, &text, sizeof text);
}

static bool issue_event(d1_walk_t *walk) {
    const d1_row_t *row = &walk->row;
    cal_event_core_t core;
    cal_event_series_t series;
    memset(&core, 0, sizeof core);
    memcpy(core.id, row->ident, D1_ID_BYTES);
    core.start_utc = row->starts_ms / MS_PER_S;
    core.end_utc = row->ends_ms / MS_PER_S;
    core.brand = row->brand;
    core.extra_brands = row->extra;
    core.status = row->status;
    core.kind = row->kind;
    core.flags = row->flags;
    if (!d1_issue(walk, CAL_PUT_EVENT, &core, sizeof core) || !issue_event_texts(walk, core.start_utc)) return false;
    memcpy(series.id, row->ident, D1_ID_BYTES);
    memcpy(series.series, row->series, D1_ID_BYTES);
    return d1_issue(walk, CAL_PUT_EVENT_SERIES, &series, sizeof series);
}

void d1_event_end(d1_walk_t *walk) {
    track_order(walk);
    if (!row_valid(walk, walk->columns) || walk->row.ends_ms < walk->row.starts_ms) {
        walk->skipped = d1_one_more(walk->skipped);
        return;
    }
    if (issue_event(walk)) mark_issued(walk, CAL_DROP_EVENT_GAP);
}

void d1_series_end(d1_walk_t *walk) {
    cal_series_t series;
    track_order(walk);
    if (!row_valid(walk, walk->columns)) {
        walk->skipped = d1_one_more(walk->skipped);
        return;
    }
    memset(&series, 0, sizeof series);
    memcpy(series.id, walk->row.ident, D1_ID_BYTES);
    memcpy(series.name, walk->row.name, walk->row.name_len);
    if (d1_issue(walk, CAL_PUT_SERIES, &series, sizeof series)) mark_issued(walk, CAL_DROP_SERIES_GAP);
}

void d1_missing_end(d1_walk_t *walk) {
    d1_arg_missing_t arg;
    memcpy(&arg, walk->arg, sizeof arg);
    if (!d1_column_ok(walk, D1_COL_ID)) return;
    if (!arg.from_lowest && memcmp(walk->row.ident, arg.after, D1_ID_BYTES) <= 0) return;
    if (memcmp(walk->row.ident, arg.upto, D1_ID_BYTES) > 0) return;
    for (size_t pos = 0; pos < walk->n_ids; pos++) {
        if (memcmp(walk->ids[pos], walk->row.ident, D1_ID_BYTES) == 0) return;
    }
    if (walk->n_ids == D1_MISSING_PAGE) {
        walk->ids_over = true;
        return;
    }
    memcpy(walk->ids[walk->n_ids++], walk->row.ident, D1_ID_BYTES);
}

void d1_row_end(d1_walk_t *walk) {
    walk->rows = d1_one_more(walk->rows);
    switch (walk->family) {
    case D1_FAMILY_EVENT: d1_event_end(walk); break;
    case D1_FAMILY_SERIES: d1_series_end(walk); break;
    case D1_FAMILY_RESV: d1_resv_end(walk); break;
    case D1_FAMILY_MISSING: d1_missing_end(walk); break;
    default: break;
    }
}

void d1_row_other(d1_walk_t *walk) {
    walk->rows = d1_one_more(walk->rows);
    if (walk->family == D1_FAMILY_MISSING) return;
    if (walk->operation == D1_OP_RESV_CHANGED) walk->stopped = true;
    walk->skipped = d1_one_more(walk->skipped);
    walk->last_good = false;
}
