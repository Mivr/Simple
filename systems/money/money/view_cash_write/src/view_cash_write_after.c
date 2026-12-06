#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static int64_t view_cash_write_effect(const money_ledger_shared_record *record) {
    int64_t amount = record->amount_cents;
    return record->direction == LEDGER_SHARED_OUT ? -amount : amount;
}

static void view_cash_write_put_still_stands(rows *builder, const view_cash_write_subject *subject, uint32_t number) {
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, number);
    const money_ledger_shared_record *correction = NULL;
    if (count == NULL) return;
    correction = money_ledger_shared_entry(subject->ledger, count->correction_entry);
    if (correction == NULL || (correction->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) return;
    rows_literal(builder, " Its correction entry ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, count->correction_entry);
    rows_literal(builder, " (");
    view_cash_write_put_direction(builder, correction->direction);
    rows_literal(builder, " ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, correction->amount_cents);
    rows_literal(builder, ") still stands; void it if the difference is now explained.");
}

static void view_cash_write_put_moved(rows *builder, const view_cash_write_subject *subject,
                                      const money_ledger_shared_count_view *figures, int64_t before) {
    const money_ledger_shared_count *count = money_ledger_shared_count_of(subject->ledger, figures->count);
    if (count == NULL || before == figures->difference_cents) return;
    rows_literal(builder, "Count ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, figures->count);
    rows_literal(builder, " of ");
    words_put_date(builder, VIEW_CASH_WRITE_KEY_DAY, count->night);
    rows_literal(builder, ": difference now ");
    words_put_signed(builder, VIEW_CASH_WRITE_KEY_MONEY, figures->difference_cents);
    rows_literal(builder, " (");
    view_cash_write_put_verdict(builder, figures->difference_cents);
    rows_literal(builder, "); it was ");
    words_put_signed(builder, VIEW_CASH_WRITE_KEY_MONEY, before);
    rows_literal(builder, ".");
    view_cash_write_put_still_stands(builder, subject, figures->count);
    rows_literal(builder, "\n");
}

void view_cash_write_put_changed_counts(rows *builder, const view_cash_write_subject *subject, uint32_t entry,
                                        bool voiding) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->ledger, entry);
    bool more = false;
    uint32_t held = 0;
    int64_t effect = 0;
    if (record == NULL) return;
    effect = view_cash_write_effect(record);
    held = view_cash_write_follow_counts(subject, entry, &more);
    for (uint32_t index = 0; index < held; index++) {
        const money_ledger_shared_count_view *figures = &subject->scratch->counts[index];
        if (subject->scratch->follows[index] == 0u) continue;
        view_cash_write_put_moved(builder, subject, figures,
                                  view_cash_write_saturating_add(figures->difference_cents, voiding ? -effect : effect));
    }
    if (more) rows_literal(builder, "Other counts after it may have changed too; see list_cash_counts.\n");
}

void view_cash_write_put_balance_now(rows *builder, const view_cash_write_subject *subject) {
    rows_literal(builder, "Book balance now: ");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, money_ledger_shared_balance(subject->ledger));
    rows_literal(builder, " EUR.\n");
}

static bool view_cash_write_nearly_full(uint64_t free_room, uint64_t capacity) {
    return free_room * 100u < capacity * VIEW_CASH_WRITE_NEARLY_FULL_PERCENT;
}

void view_cash_write_put_nearly_full(rows *builder, const view_cash_write_subject *subject) {
    money_ledger_shared_space space;
    if (!money_ledger_shared_space_of(subject->ledger, &space)) return;
    if (!view_cash_write_nearly_full(space.entries_free, LEDGER_SHARED_ENTRIES_CAP) &&
        !view_cash_write_nearly_full(space.counts_free, LEDGER_SHARED_COUNTS_CAP) &&
        !view_cash_write_nearly_full(space.voids_free, LEDGER_SHARED_VOIDS_CAP) &&
        !view_cash_write_nearly_full(space.text_free, LEDGER_SHARED_TEXT_POOL)) {
        return;
    }
    rows_literal(builder, "Warning: the cash ledger is nearly full: room for ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, space.entries_free);
    rows_literal(builder, " more entries, ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, space.counts_free);
    rows_literal(builder, " counts, ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, space.voids_free);
    rows_literal(builder, " voids and ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, space.text_free);
    rows_literal(builder, " bytes of text.\n");
}

void view_cash_write_put_note_warning(rows *builder, bool note_missing) {
    if (!note_missing) return;
    rows_literal(builder, "Warning: the note was not recorded completely; the entry stands and shows \"note "
                          "incomplete\".\n");
}

void view_cash_write_put_entry_after(rows *builder, const view_cash_write_subject *subject, uint32_t entry) {
    view_cash_write_put_entry_line(builder, subject, entry);
    if ((subject->answered->flags & LEDGER_SHARED_FLAG_BEFORE_COUNT) != 0u) {
        view_cash_write_put_changed_counts(builder, subject, entry, false);
    }
    view_cash_write_put_note_warning(builder, money_ledger_shared_note_missing(subject->ledger, entry));
    view_cash_write_put_balance_now(builder, subject);
    view_cash_write_put_nearly_full(builder, subject);
}
