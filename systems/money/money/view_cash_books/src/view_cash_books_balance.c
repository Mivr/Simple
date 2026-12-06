#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

typedef struct view_cash_books_since {
    int64_t in_cents;
    int64_t out_cents;
    uint32_t in_entries;
    uint32_t out_entries;
} view_cash_books_since;

typedef struct view_cash_books_gather {
    const money_ledger_shared_ledger *ledger;
    const money_ledger_shared_count *count;
    view_cash_books_since figures;
    bool after;
    uint8_t reserved[7];
} view_cash_books_gather;

static void view_cash_books_put_balance(rows *builder, const view_cash_books_subject *subject) {
    const money_answered_cash_books *answered = subject->answered;
    if (answered->night_given == 0) {
        rows_literal(builder, "Book balance now: ");
        rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, money_ledger_shared_balance(subject->ledger));
        rows_literal(builder, " EUR; the last line is on night ");
        words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, money_ledger_shared_last_night(subject->ledger));
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, "Book balance after night ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, answered->night);
    rows_literal(builder, " (");
    view_cash_books_put_weekday(builder, answered->night);
    rows_literal(builder, "): ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, money_ledger_shared_balance_after(subject->ledger, answered->night));
    rows_literal(builder, " EUR.\n");
}

static void view_cash_books_put_counted_by(rows *builder, const view_cash_books_subject *subject,
                                           const money_ledger_shared_count *count) {
    rows_literal(builder, "Last count: count ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, count->count);
    rows_literal(builder, " of ");
    words_put_date(builder, VIEW_CASH_BOOKS_KEY_DATE, count->night);
    rows_literal(builder, ", counted ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, count->counted_cents);
    if ((count->flags & LEDGER_SHARED_COUNT_IMPORTED) != 0) {
        rows_literal(builder, " EUR, imported");
        return;
    }
    rows_literal(builder, " EUR by ");
    view_cash_books_put_person(builder, subject->venue, count->recorded_by);
    rows_literal(builder, " ");
    words_put_time(builder, VIEW_CASH_BOOKS_KEY_TIME, view_cash_books_clamped_moment(count->counted_utc), VIEW_CASH_BOOKS_UTC_OFFSET_S);
}

static void view_cash_books_put_booked_as(rows *builder, const view_cash_books_subject *subject,
                                          const money_ledger_shared_count *count) {
    const money_ledger_shared_record *correction = money_ledger_shared_entry(subject->ledger, count->correction_entry);
    if (correction == NULL) {
        rows_literal(builder, " Not booked.\n");
        return;
    }
    rows_literal(builder, " Booked as correction entry ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, count->correction_entry);
    rows_literal(builder, (correction->flags & LEDGER_SHARED_FLAG_VOIDED) != 0 ? ", since voided.\n" : ".\n");
}

static void view_cash_books_put_last_count(rows *builder, const view_cash_books_subject *subject,
                                           const money_ledger_shared_count_view *figures) {
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, figures->count);
    if (count == NULL) return;
    view_cash_books_put_counted_by(builder, subject, count);
    rows_literal(builder, "; the book said ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_BALANCE, figures->book_cents);
    rows_literal(builder, " before it; difference ");
    words_put_signed(builder, VIEW_CASH_BOOKS_KEY_DIFFERENCE, figures->difference_cents);
    rows_literal(builder, " EUR (");
    view_cash_books_put_verdict(builder, figures->difference_cents);
    rows_literal(builder, ").");
    view_cash_books_put_booked_as(builder, subject, count);
}

static void view_cash_books_add_since(view_cash_books_gather *gather, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(gather->ledger, entry);
    if (record == NULL || entry == gather->count->correction_entry) return;
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return;
    if (record->direction == LEDGER_SHARED_OUT) {
        gather->figures.out_cents += record->amount_cents;
        gather->figures.out_entries++;
    } else {
        gather->figures.in_cents += record->amount_cents;
        gather->figures.in_entries++;
    }
}

static void view_cash_books_sum_page(view_cash_books_gather *gather, const money_ledger_shared_view *views, size_t got) {
    for (size_t slot = 0; slot < got; slot++) {
        if (gather->after && views[slot].entry != 0) view_cash_books_add_since(gather, views[slot].entry);
        if (views[slot].count == gather->count->count) gather->after = true;
    }
}

static view_cash_books_since view_cash_books_gather_since(const view_cash_books_subject *subject,
                                                          const money_ledger_shared_count *count, int32_t up_to_night) {
    money_ledger_shared_filter filter = {.from_night = count->night, .to_night = up_to_night, .with_counts = 1};
    view_cash_books_gather gather = {.ledger = subject->ledger, .count = count};
    money_ledger_shared_view *views = subject->scratch->views;
    money_ledger_shared_page page = {.skip = 0, .cap = VIEW_CASH_BOOKS_PAGE_LINES, .matched = 0};
    size_t got;
    do {
        got = money_ledger_shared_lines(subject->ledger, &filter, &page, views);
        view_cash_books_sum_page(&gather, views, got);
        page.skip += got;
    } while (got > 0 && page.skip < page.matched);
    return gather.figures;
}

static void view_cash_books_put_since(rows *builder, const view_cash_books_subject *subject,
                                      const money_ledger_shared_count *count, int32_t up_to_night) {
    view_cash_books_since since = view_cash_books_gather_since(subject, count, up_to_night);
    rows_literal(builder, "Since then: in ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, since.in_cents);
    rows_literal(builder, " EUR in ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, since.in_entries, &(words_noun){"entry", "entries"});
    rows_literal(builder, ", out ");
    rows_cents(builder, VIEW_CASH_BOOKS_KEY_AMOUNT, since.out_cents);
    rows_literal(builder, " EUR in ");
    words_put_count(builder, VIEW_CASH_BOOKS_KEY_NUMBER, since.out_entries, &(words_noun){"entry", "entries"});
    rows_literal(builder, ".\n");
}

static bool view_cash_books_nearly_full(uint64_t room, uint64_t capacity) {
    return room * 100u < capacity * VIEW_CASH_BOOKS_NEARLY_FULL_PERCENT;
}

void view_cash_books_put_nearly_full(rows *builder, const money_ledger_shared_ledger *ledger) {
    money_ledger_shared_space space;
    if (!money_ledger_shared_space_of(ledger, &space)) return;
    if (!view_cash_books_nearly_full(space.entries_free, LEDGER_SHARED_ENTRIES_CAP) &&
        !view_cash_books_nearly_full(space.counts_free, LEDGER_SHARED_COUNTS_CAP) &&
        !view_cash_books_nearly_full(space.voids_free, LEDGER_SHARED_VOIDS_CAP) &&
        !view_cash_books_nearly_full(space.text_free, LEDGER_SHARED_TEXT_POOL)) {
        return;
    }
    rows_literal(builder, "Warning: the cash ledger is nearly full: room for ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, space.entries_free);
    rows_literal(builder, " more entries, ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, space.counts_free);
    rows_literal(builder, " counts, ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, space.voids_free);
    rows_literal(builder, " voids and ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, space.text_free);
    rows_literal(builder, " bytes of text.\n");
}

static void view_cash_books_put_last(rows *builder, const view_cash_books_subject *subject, int32_t up_to_night) {
    money_ledger_shared_count_view figures;
    uint32_t last = money_ledger_shared_last_count(subject->ledger, up_to_night);
    if (last == 0 || !money_ledger_shared_count_view_of(subject->ledger, last, &figures)) {
        rows_literal(builder, "Last count: none.\n");
        return;
    }
    view_cash_books_put_last_count(builder, subject, &figures);
    view_cash_books_put_since(builder, subject, money_ledger_shared_count_of(subject->ledger, last), up_to_night);
}

void view_cash_books_fill_balance(rows *builder, const void *subject) {
    const view_cash_books_subject *held = subject;
    int32_t up_to_night = held->answered->night_given != 0 ? held->answered->night : MONEY_NIGHT_MAX;
    rows_begin(builder, VIEW_CASH_BOOKS_SHAPE_HEAD);
    if (held->ledger->n_entries == 0 && held->ledger->n_counts == 0) {
        rows_literal(builder, "The cash ledger is empty: no entries and no counts.\n");
    } else {
        view_cash_books_put_balance(builder, held);
        view_cash_books_put_last(builder, held, up_to_night);
    }
    view_cash_books_put_nearly_full(builder, held->ledger);
}
