#include "systems/club/staff/labourtool/src/labourtool_coverage.h"

typedef struct {
    uint32_t nights;
    uint32_t failing;
    uint32_t incomplete;
} tally_t;

static tally_t count_nights(const labourtool_run_t *run, int32_t from_day, int32_t to_day) {
    tally_t tally = {0, 0, 0};
    int32_t night;
    for (night = from_day; night <= to_day; night++) {
        const contracts_coverage_t *coverage = &run->ctx->coverage;
        if (!labourtool_cover_night(run, night) || !labourtool_has_receipts(coverage)) continue;
        tally.nights++;
        if (labourtool_any_fails(coverage)) {
            tally.failing++;
        } else if (labourtool_any_incomplete(coverage)) {
            tally.incomplete++;
        }
    }
    return tally;
}

static void put_register(core_buf_t *text, const contracts_cover_t *cover, const char *word) {
    labourtool_takings_t takings = labourtool_takings(cover);
    labourtool_put(text, " | ");
    labourtool_put(text, word);
    core_buf_put_char(text, ' ');
    labourtool_put_cents(text, takings.cents);
    labourtool_put(text, " EUR ");
    core_buf_put_u64(text, takings.receipts);
    labourtool_put(text, " rc");
}

static void put_night_line(labourtool_page_t *page, const contracts_coverage_t *coverage) {
    core_buf_t *text = page->text;
    labourtool_page_begin(page);
    labourtool_put_date(text, coverage->night);
    core_buf_put_char(text, ' ');
    labourtool_put_wkd(text, coverage->night);
    put_register(text, &coverage->registers[CONTRACTS_COVER_BAR], "bar");
    put_register(text, &coverage->registers[CONTRACTS_COVER_DOOR], "door");
    labourtool_put(text, " | ");
    if (labourtool_any_fails(coverage)) {
        labourtool_put(text, "fails: ");
        labourtool_put_failures(text, coverage);
    } else if (labourtool_any_incomplete(coverage)) {
        labourtool_put(text, "incomplete (");
        labourtool_put_incomplete_registers(text, coverage);
        core_buf_put_char(text, ')');
    } else {
        labourtool_put(text, "ok");
    }
    labourtool_page_end(page);
}

static void put_group(const labourtool_run_t *run, labourtool_page_t *page, int32_t from_day, int32_t to_day,
                      bool failing) {
    int32_t night;
    for (night = from_day; night <= to_day; night++) {
        const contracts_coverage_t *coverage = &run->ctx->coverage;
        if (!labourtool_cover_night(run, night) || !labourtool_has_receipts(coverage)) continue;
        if (labourtool_any_fails(coverage) != failing) continue;
        put_night_line(page, coverage);
    }
}

bool labourtool_coverage_range(labourtool_run_t *run, int32_t from_day, int32_t to_day, size_t offset,
                               core_buf_t *text) {
    tally_t tally = count_nights(run, from_day, to_day);
    labourtool_page_t page;
    labourtool_put(text, "Coverage ");
    labourtool_put_date(text, from_day);
    labourtool_put(text, " to ");
    labourtool_put_date(text, to_day);
    labourtool_put(text, ": ");
    labourtool_put_count(text, tally.nights, "night", "nights");
    labourtool_put(text, " with receipts, ");
    core_buf_put_u64(text, tally.failing);
    labourtool_put(text, " fail, ");
    core_buf_put_u64(text, tally.incomplete);
    labourtool_put_line(text, " incomplete.");
    labourtool_page_start(&page, text, offset);
    put_group(run, &page, from_day, to_day, true);
    put_group(run, &page, from_day, to_day, false);
    labourtool_page_finish(&page, " more");
    return true;
}
