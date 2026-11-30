#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const char *const summary_names[] = {"from_date", "to_date", "offset"};

typedef struct {
    uint32_t exact, till_change, recheck, real_gap, booked;
    int64_t differences;
} count_tally_t;

static void put_head(core_buf_t *text, const ledger_totals_t *totals) {
    ledgertool_put(text, "Cash ledger from ");
    ledgertool_put_date(text, totals->from_night);
    ledgertool_put(text, " to ");
    ledgertool_put_date(text, totals->to_night);
    ledgertool_put(text, " (");
    ledgertool_put_count(text, (uint64_t)(totals->to_night - totals->from_night) + 1u, "night", "nights");
    ledgertool_put_line(text, "). Amounts in EUR.");
    ledgertool_put(text, "Book balance before ");
    ledgertool_put_date(text, totals->from_night);
    ledgertool_put(text, ": ");
    ledgertool_put_cents(text, totals->opening_cents);
    ledgertool_put(text, "; after ");
    ledgertool_put_date(text, totals->to_night);
    ledgertool_put(text, ": ");
    ledgertool_put_cents(text, totals->closing_cents);
    ledgertool_put(text, "; change ");
    ledgertool_put_signed_cents(text, totals->closing_cents - totals->opening_cents);
    ledgertool_put_line(text, ".");
}

static void put_flows(core_buf_t *text, const ledger_totals_t *totals) {
    ledgertool_put(text, "In ");
    ledgertool_put_cents(text, totals->in_cents);
    ledgertool_put(text, " in ");
    ledgertool_put_count(text, totals->in_entries, "entry", "entries");
    ledgertool_put(text, "; out ");
    ledgertool_put_cents(text, totals->out_cents);
    ledgertool_put(text, " in ");
    ledgertool_put_count(text, totals->out_entries, "entry", "entries");
    if (totals->voided > 0) {
        ledgertool_put(text, "; ");
        ledgertool_put_count(text, totals->voided, "voided entry", "voided entries");
        ledgertool_put(text, " not counted");
    }
    ledgertool_put_line(text, ".");
}

static void put_cell(core_buf_t *text, const ledger_totals_t *totals, uint8_t direction, uint8_t kind,
                     uint8_t category) {
    if (totals->entries[direction][kind][category] == 0) return;
    ledgertool_put_direction(text, direction);
    ledgertool_put(text, " ");
    ledgertool_put_str(text, ledger_kind_name(kind));
    ledgertool_put(text, "/");
    ledgertool_put_str(text, ledger_category_name(category));
    ledgertool_put(text, " ");
    ledgertool_put_cents(text, totals->cents[direction][kind][category]);
    ledgertool_put(text, " (");
    ledgertool_put_count(text, totals->entries[direction][kind][category], "entry", "entries");
    ledgertool_put_line(text, ")");
}

static void put_cells(core_buf_t *text, const ledger_totals_t *totals) {
    uint8_t direction, kind, category;
    for (direction = LEDGER_IN; direction <= LEDGER_OUT; direction++) {
        for (kind = 1; kind < LEDGER_KIND_SLOTS; kind++) {
            for (category = 1; category < LEDGER_CATEGORY_SLOTS; category++) {
                put_cell(text, totals, direction, kind, category);
            }
        }
    }
}

static void put_till_booked(core_buf_t *text, const ledger_totals_t *totals) {
    if (totals->till_entries == 0) return;
    ledgertool_put(text, "Till cash booked: ");
    ledgertool_put_cents(text, totals->till_cents);
    ledgertool_put(text, " in ");
    ledgertool_put_count(text, totals->till_entries, "entry", "entries");
    ledgertool_put_line(text, ".");
}

static void tally_count(const ledgertool_ctx_t *ctx, const ledger_count_view_t *view, count_tally_t *tally) {
    const ledger_count_t *count = ledger_count(ctx->ledger, view->count);
    int64_t size = view->difference_cents < 0 ? -view->difference_cents : view->difference_cents;
    if (size == 0) tally->exact++;
    else if (size <= LEDGERTOOL_TILL_CHANGE_CENTS) tally->till_change++;
    else if (size <= LEDGERTOOL_RECHECK_CENTS) tally->recheck++;
    else tally->real_gap++;
    tally->differences += view->difference_cents;
    if (count != NULL && count->correction_entry != 0) tally->booked++;
}

static void gather_counts(ledgertool_ctx_t *ctx, int32_t from_night, int32_t to_night, count_tally_t *tally,
                          size_t *matched) {
    size_t skip = 0, got, at;
    do {
        got = ledger_counts_between(ctx->ledger, from_night, to_night, skip, ctx->counts_before,
                                    LEDGERTOOL_COUNTS_COMPARED, matched);
        for (at = 0; at < got; at++) tally_count(ctx, &ctx->counts_before[at], tally);
        skip += got;
    } while (got > 0 && skip < *matched);
}

static void put_counts(core_buf_t *text, ledgertool_ctx_t *ctx, int32_t from_night, int32_t to_night) {
    count_tally_t tally;
    size_t matched = 0;
    memset(&tally, 0, sizeof tally);
    gather_counts(ctx, from_night, to_night, &tally, &matched);
    if (matched == 0) {
        ledgertool_put_line(text, "Counts: none.");
        return;
    }
    ledgertool_put(text, "Counts: ");
    ledgertool_put_u64(text, matched);
    ledgertool_put(text, ": exact ");
    ledgertool_put_u64(text, tally.exact);
    ledgertool_put(text, ", till change ");
    ledgertool_put_u64(text, tally.till_change);
    ledgertool_put(text, ", recheck ");
    ledgertool_put_u64(text, tally.recheck);
    ledgertool_put(text, ", real gap ");
    ledgertool_put_u64(text, tally.real_gap);
    ledgertool_put(text, "; differences sum ");
    ledgertool_put_signed_cents(text, tally.differences);
    ledgertool_put(text, "; ");
    ledgertool_put_count(text, tally.booked, "booked as a correction", "booked as corrections");
    ledgertool_put_line(text, ".");
}

static bool summary_args(const json_value_t *args, int32_t *from_night, int32_t *to_night, uint32_t *offset,
                         core_buf_t *text) {
    *offset = 0;
    if (!ledgertool_args_object(args, text)) return false;
    if (!ledgertool_args_known(args, summary_names, sizeof summary_names / sizeof summary_names[0], text)) {
        return false;
    }
    if (!ledgertool_range_required(args, from_night, to_night, text)) return false;
    return ledgertool_arg_offset(args, LEDGERTOOL_RANGE_MAX_NIGHTS, offset, text) != LEDGERTOOL_ARG_BAD;
}

static void write_summary(core_buf_t *text, ledgertool_ctx_t *ctx, int32_t from_night, int32_t to_night,
                          uint32_t offset) {
    size_t start = core_buf_len(text);
    if (!ledger_totals(ctx->ledger, from_night, to_night, &ctx->totals)) return;
    put_head(text, &ctx->totals);
    put_flows(text, &ctx->totals);
    put_cells(text, &ctx->totals);
    put_till_booked(text, &ctx->totals);
    put_counts(text, ctx, from_night, to_night);
    ledgertool_put_till_section(text, ctx, from_night, to_night, offset, start);
}

bool ledgertool_get_cash_summary(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    int32_t from_night = 0, to_night = 0;
    uint32_t offset = 0;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (summary_args(args, &from_night, &to_night, &offset, text)) {
        write_summary(text, bound, from_night, to_night, offset);
        *is_error = false;
    }
    return !core_buf_overflow(text);
}
