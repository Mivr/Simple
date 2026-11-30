#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const char *const balance_names[] = {"date"};

typedef struct {
    int64_t in_cents, out_cents;
    uint32_t in_entries, out_entries;
} since_t;

static void put_balance(core_buf_t *text, const ledgertool_ctx_t *ctx, bool dated, int32_t night) {
    if (!dated) {
        ledgertool_put(text, "Book balance now: ");
        ledgertool_put_cents(text, ledger_balance(ctx->ledger));
        ledgertool_put(text, " EUR; the last line is on night ");
        ledgertool_put_date(text, ledger_last_night(ctx->ledger));
        ledgertool_put_line(text, ".");
        return;
    }
    ledgertool_put(text, "Book balance after night ");
    ledgertool_put_date(text, night);
    ledgertool_put(text, " (");
    ledgertool_put_weekday(text, night);
    ledgertool_put(text, "): ");
    ledgertool_put_cents(text, ledger_balance_after(ctx->ledger, night));
    ledgertool_put_line(text, " EUR.");
}

static void put_counted_by(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_t *count) {
    ledgertool_put(text, "Last count: count ");
    ledgertool_put_u64(text, count->count);
    ledgertool_put(text, " of ");
    ledgertool_put_date(text, count->night);
    ledgertool_put(text, ", counted ");
    ledgertool_put_cents(text, count->counted_cents);
    if ((count->flags & LEDGER_COUNT_IMPORTED) != 0) {
        ledgertool_put(text, " EUR, imported");
        return;
    }
    ledgertool_put(text, " EUR by ");
    ledgertool_put_person(text, ctx, count->recorded_by);
    ledgertool_put(text, " ");
    ledgertool_put_local_time(text, count->counted_utc);
}

static void put_booked_as(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_t *count) {
    const ledger_record_t *correction = ledger_entry(ctx->ledger, count->correction_entry);
    if (correction == NULL) {
        ledgertool_put_line(text, " Not booked.");
        return;
    }
    ledgertool_put(text, " Booked as correction entry ");
    ledgertool_put_u64(text, count->correction_entry);
    ledgertool_put_line(text, (correction->flags & LEDGER_FLAG_VOIDED) != 0 ? ", since voided." : ".");
}

static void put_last_count(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_view_t *view) {
    const ledger_count_t *count = ledger_count(ctx->ledger, view->count);
    put_counted_by(text, ctx, count);
    ledgertool_put(text, "; the book said ");
    ledgertool_put_cents(text, view->book_cents);
    ledgertool_put(text, " before it; difference ");
    ledgertool_put_signed_cents(text, view->difference_cents);
    ledgertool_put(text, " EUR (");
    ledgertool_put_verdict(text, view->difference_cents);
    ledgertool_put(text, ").");
    put_booked_as(text, ctx, count);
}

static void add_since(const ledgertool_ctx_t *ctx, uint32_t entry, uint32_t left_out, since_t *since) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    if (record == NULL || entry == left_out || (record->flags & LEDGER_FLAG_VOIDED) != 0) return;
    if (record->direction == LEDGER_OUT) {
        since->out_cents += record->amount_cents;
        since->out_entries++;
    } else {
        since->in_cents += record->amount_cents;
        since->in_entries++;
    }
}

static void sum_page(const ledgertool_ctx_t *ctx, size_t got, const ledger_count_t *count, bool *after,
                     since_t *since) {
    size_t at;
    for (at = 0; at < got; at++) {
        const ledger_view_t *view = &ctx->views[at];
        if (*after && view->entry != 0) add_since(ctx, view->entry, count->correction_entry, since);
        if (view->count == count->count) *after = true;
    }
}

static void gather_since(ledgertool_ctx_t *ctx, const ledger_count_t *count, int32_t up_to_night, since_t *since) {
    ledger_filter_t filter;
    size_t skip = 0, matched = 0, got;
    bool after = false;
    memset(&filter, 0, sizeof filter);
    filter.from_night = count->night;
    filter.to_night = up_to_night;
    filter.with_counts = 1;
    do {
        got = ledger_lines(ctx->ledger, &filter, skip, ctx->views, LEDGERTOOL_PAGE_LINES, &matched);
        sum_page(ctx, got, count, &after, since);
        skip += got;
    } while (got > 0 && skip < matched);
}

static void put_since(core_buf_t *text, ledgertool_ctx_t *ctx, const ledger_count_t *count, int32_t up_to_night) {
    since_t since;
    memset(&since, 0, sizeof since);
    gather_since(ctx, count, up_to_night, &since);
    ledgertool_put(text, "Since then: in ");
    ledgertool_put_cents(text, since.in_cents);
    ledgertool_put(text, " EUR in ");
    ledgertool_put_count(text, since.in_entries, "entry", "entries");
    ledgertool_put(text, ", out ");
    ledgertool_put_cents(text, since.out_cents);
    ledgertool_put(text, " EUR in ");
    ledgertool_put_count(text, since.out_entries, "entry", "entries");
    ledgertool_put_line(text, ".");
}

static void write_balance(core_buf_t *text, ledgertool_ctx_t *ctx, bool dated, int32_t night) {
    int32_t up_to_night = dated ? night : LEDGER_NIGHT_MAX;
    ledger_count_view_t view;
    uint32_t last;
    if (ctx->ledger->n_entries == 0 && ctx->ledger->n_counts == 0) {
        ledgertool_put_line(text, "The cash ledger is empty: no entries and no counts.");
        return;
    }
    put_balance(text, ctx, dated, night);
    last = ledger_last_count(ctx->ledger, up_to_night);
    if (last == 0 || !ledger_count_view(ctx->ledger, last, &view)) {
        ledgertool_put_line(text, "Last count: none.");
        return;
    }
    put_last_count(text, ctx, &view);
    put_since(text, ctx, ledger_count(ctx->ledger, last), up_to_night);
}

bool ledgertool_get_cash_balance(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    int32_t night = 0;
    ledgertool_arg_t got = LEDGERTOOL_ARG_BAD;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (ledgertool_args_object(args, text) && ledgertool_args_known(args, balance_names, 1, text)) {
        got = ledgertool_arg_listing_night(args, "date", &night, text);
    }
    if (got != LEDGERTOOL_ARG_BAD) {
        write_balance(text, bound, got == LEDGERTOOL_ARG_GIVEN, night);
        ledgertool_put_nearly_full(text, bound);
        *is_error = false;
    }
    return !core_buf_overflow(text);
}
