#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/sync/sync_view/src/sync_view_glue.h"

static void sync_view_put_pull(rows *builder, int64_t utc) {
    rows_literal(builder, ": last successful pull ");
    if (utc == 0) {
        rows_literal(builder, "never");
        return;
    }
    words_put_time(builder, SYNC_VIEW_KEY_TIME, utc, SYNC_VIEW_UTC_OFFSET_S);
}

static void sync_view_put_failure(rows *builder, const outside_status_line *line) {
    rows_literal(builder, "; last failure ");
    if (line->last_failure_utc == 0 && line->last_outcome != OUTCALL_OUTCOME_NOT_CONFIGURED) {
        rows_literal(builder, "none");
        return;
    }
    if (line->last_failure_utc != 0) {
        words_put_time(builder, SYNC_VIEW_KEY_TIME, line->last_failure_utc, SYNC_VIEW_UTC_OFFSET_S);
        rows_literal(builder, ": ");
    }
    sync_view_put_outcome(builder, line->last_outcome);
}

static void sync_view_put_counts(rows *builder, const outside_status_line *line, sync_view_counts counts) {
    rows_literal(builder, "; waiting changes ");
    rows_unsigned(builder, SYNC_VIEW_KEY_WAITING, counts.waiting);
    rows_literal(builder, "; failed changes ");
    rows_unsigned(builder, SYNC_VIEW_KEY_FAILED, counts.failed);
    if (line->skipped_records == 0u) return;
    rows_literal(builder, "; skipped records ");
    rows_unsigned(builder, SYNC_VIEW_KEY_SKIPPED, line->skipped_records);
}

void sync_view_put_line(rows *builder, const sync_view_subject *subject, unsigned adapter) {
    outside_status_line line;
    rows_begin(builder, SYNC_VIEW_SHAPE_LINE);
    rows_text(builder, SYNC_VIEW_KEY_NAME, core_str_from_cstr(sync_view_name_of(adapter)));
    if (!outside_status_line_of(subject->status, adapter, &line)) {
        rows_literal(builder, ": status unavailable.\n");
        return;
    }
    sync_view_put_pull(builder, line.last_ok_utc);
    sync_view_put_failure(builder, &line);
    sync_view_put_counts(builder, &line, sync_view_counts_of(subject, adapter));
    rows_literal(builder, line.in_flight != 0u ? "; a call is running now.\n" : "; idle.\n");
}

void sync_view_fill_status(rows *builder, const void *subject) {
    rows_begin(builder, SYNC_VIEW_SHAPE_HEAD);
    rows_unsigned(builder, SYNC_VIEW_KEY_COUNT, SYNC_VIEW_ADAPTERS);
    rows_literal(builder, " outside systems.\n");
    for (unsigned adapter = 0; adapter < SYNC_VIEW_ADAPTERS; adapter++) sync_view_put_line(builder, subject, adapter);
}

static void sync_view_put_names(rows *builder, uint8_t systems) {
    bool first = true;
    for (unsigned adapter = 0; adapter < SYNC_VIEW_ADAPTERS; adapter++) {
        if ((systems & (1u << adapter)) == 0u) continue;
        if (!first) rows_literal(builder, ", ");
        rows_text(builder, SYNC_VIEW_KEY_NAME, core_str_from_cstr(sync_view_name_of(adapter)));
        first = false;
    }
}

void sync_view_fill_requested(rows *builder, const void *subject) {
    const sync_view_subject *view_subject = subject;
    uint8_t systems = view_subject->answered->systems;
    rows_begin(builder, SYNC_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Requested a sync of ");
    sync_view_put_names(builder, systems);
    rows_literal(builder, "; it runs in the background.\n");
    for (unsigned adapter = 0; adapter < SYNC_VIEW_ADAPTERS; adapter++) {
        if ((systems & (1u << adapter)) != 0u) sync_view_put_line(builder, view_subject, adapter);
    }
}
