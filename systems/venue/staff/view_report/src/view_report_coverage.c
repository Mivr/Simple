#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_report/src/view_report_glue.h"

typedef struct tally {
    uint32_t nights;
    uint32_t failing;
    uint32_t incomplete;
} tally;

static uint8_t state_of(const contracts_night_cover *cover) {
    if (view_report_any_fails(cover)) return VIEW_REPORT_STATE_FAILS;
    return view_report_any_incomplete(cover) ? VIEW_REPORT_STATE_INCOMPLETE : VIEW_REPORT_STATE_OK;
}

static tally classify_nights(const view_report_subject *subject, const view_report_range *range) {
    tally counted = {0, 0, 0};
    for (int32_t night = range->from_day; night <= range->to_day; night++) {
        uint8_t *state = &subject->scratch->night_state[night - range->from_day];
        const contracts_night_cover *cover = &subject->scratch->cover;
        *state = VIEW_REPORT_NO_STATE;
        if (!view_report_cover_night(subject, night) || !view_report_has_receipts(cover)) continue;
        *state = state_of(cover);
        counted.nights++;
        if (*state == VIEW_REPORT_STATE_FAILS) counted.failing++;
        if (*state == VIEW_REPORT_STATE_INCOMPLETE) counted.incomplete++;
    }
    return counted;
}

static tally classify(const view_report_subject *subject, const view_report_range *range) {
    view_report_scratch *scratch = subject->scratch;
    tally counted;
    if (scratch->nights_ready == 0) {
        counted = classify_nights(subject, range);
        scratch->night_tally[0] = counted.nights;
        scratch->night_tally[1] = counted.failing;
        scratch->night_tally[2] = counted.incomplete;
        scratch->nights_ready = 1;
    }
    return (tally){scratch->night_tally[0], scratch->night_tally[1], scratch->night_tally[2]};
}

static void put_register(rows *builder, const contracts_cover *cover, const char *word) {
    view_report_takings takings = view_report_takings_of(cover);
    rows_literal(builder, " | ");
    rows_literal(builder, word);
    rows_literal(builder, " ");
    rows_cents(builder, VIEW_REPORT_KEY_MONEY, takings.cents);
    rows_literal(builder, " EUR ");
    rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, takings.receipts);
    rows_literal(builder, " rc");
}

static void put_line_verdict(rows *builder, const contracts_night_cover *cover) {
    if (view_report_any_fails(cover)) {
        rows_literal(builder, "fails: ");
        view_report_put_failures(builder, cover);
    } else if (view_report_any_incomplete(cover)) {
        rows_literal(builder, "incomplete (");
        view_report_put_incomplete_registers(builder, cover);
        rows_literal(builder, ")");
    } else {
        rows_literal(builder, "ok");
    }
}

static void put_night_line(view_report_run *run, const contracts_night_cover *cover) {
    rows *builder = run->builder;
    view_report_page_begin(run);
    words_put_date(builder, VIEW_REPORT_KEY_DAY, cover->night);
    rows_literal(builder, " ");
    view_report_put_wkd(builder, cover->night);
    put_register(builder, &cover->registers[CONTRACTS_COVER_BAR], "bar");
    put_register(builder, &cover->registers[CONTRACTS_COVER_DOOR], "door");
    rows_literal(builder, " | ");
    put_line_verdict(builder, cover);
    view_report_page_end(run);
}

static void put_group(view_report_run *run, uint8_t want_fails) {
    for (int32_t night = run->range.from_day; night <= run->range.to_day; night++) {
        uint8_t state = run->subject->scratch->night_state[night - run->range.from_day];
        if (state == VIEW_REPORT_NO_STATE || (state == VIEW_REPORT_STATE_FAILS) != (want_fails != 0)) continue;
        if (view_report_cover_night(run->subject, night)) put_night_line(run, &run->subject->scratch->cover);
    }
}

static void put_range_head(view_report_run *run, const tally *counted) {
    rows *builder = run->builder;
    rows_begin(builder, VIEW_REPORT_SHAPE_HEAD);
    rows_literal(builder, "Coverage ");
    words_put_date(builder, VIEW_REPORT_KEY_DAY, run->range.from_day);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_REPORT_KEY_DAY, run->range.to_day);
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_REPORT_KEY_COUNT, counted->nights, &(words_noun){"night", "nights"});
    rows_literal(builder, " with receipts, ");
    rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, counted->failing);
    rows_literal(builder, " fail, ");
    rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, counted->incomplete);
    rows_literal(builder, " incomplete.\n");
}

static void put_range(view_report_run *run) {
    tally counted = classify(run->subject, &run->range);
    put_range_head(run, &counted);
    view_report_page_start(run, run->subject->answered->offset);
    put_group(run, 1);
    put_group(run, 0);
    view_report_page_finish(run);
}

static void put_amounts(rows *builder, const contracts_night_cover *cover) {
    view_report_takings bar = view_report_takings_of(&cover->registers[CONTRACTS_COVER_BAR]);
    view_report_takings door = view_report_takings_of(&cover->registers[CONTRACTS_COVER_DOOR]);
    rows_literal(builder, "bar ");
    rows_cents(builder, VIEW_REPORT_KEY_MONEY, bar.cents);
    rows_literal(builder, " EUR in ");
    words_put_count(builder, VIEW_REPORT_KEY_COUNT, bar.receipts, &(words_noun){"receipt", "receipts"});
    rows_literal(builder, ", door ");
    rows_cents(builder, VIEW_REPORT_KEY_MONEY, door.cents);
    rows_literal(builder, " EUR in ");
    words_put_count(builder, VIEW_REPORT_KEY_COUNT, door.receipts, &(words_noun){"receipt", "receipts"});
}

static void put_head_verdict(rows *builder, const contracts_night_cover *cover) {
    if (view_report_any_fails(cover)) {
        rows_literal(builder, "Fails: ");
        view_report_put_failures(builder, cover);
    } else {
        rows_literal(builder, view_report_any_incomplete(cover) ? "incomplete" : "ok");
    }
}

static void put_night_head(rows *builder, const contracts_night_cover *cover) {
    rows_begin(builder, VIEW_REPORT_SHAPE_HEAD);
    rows_literal(builder, "Night ");
    words_put_date(builder, VIEW_REPORT_KEY_DAY, cover->night);
    rows_literal(builder, " (");
    view_report_put_weekday(builder, cover->night);
    rows_literal(builder, "): ");
    if (!view_report_has_receipts(cover)) {
        rows_literal(builder, "no receipts.\n");
        return;
    }
    put_amounts(builder, cover);
    rows_literal(builder, ". ");
    put_head_verdict(builder, cover);
    rows_literal(builder, ".\n");
}

static void put_one_night(view_report_run *run, int32_t night) {
    const contracts_night_cover *cover = &run->subject->scratch->cover;
    bool counted = view_report_cover_night(run->subject, night);
    put_night_head(run->builder, cover);
    if (!counted || !view_report_has_receipts(cover)) return;
    view_report_put_register_detail(run->builder, run->subject, CONTRACTS_COVER_BAR);
    view_report_put_register_detail(run->builder, run->subject, CONTRACTS_COVER_DOOR);
    if (cover->clock_change == 0) return;
    rows_literal(run->builder, "Hours are counted from 12:00; on this night an hour label is one off against the shift times.\n");
}

void view_report_fill_coverage(rows *builder, const void *subject) {
    const view_report_subject *view_subject = subject;
    view_report_run run = {.subject = view_subject, .builder = builder};
    if (!view_report_nights_of(view_subject, &run.range)) return;
    if (view_subject->answered->to_day == 0 && view_subject->answered->from_day != 0) {
        put_one_night(&run, run.range.from_day);
        return;
    }
    put_range(&run);
}
