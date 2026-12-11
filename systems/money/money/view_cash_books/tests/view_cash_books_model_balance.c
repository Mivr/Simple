#include <stdio.h>
#include <string.h>

#include "systems/money/money/view_cash_books/tests/view_cash_books_model.h"

enum { ENTRY_SLOTS = 6144, NO_SLOT = 0x7FFFFFFF };

static char expected[MODEL_TEXT_BYTES];
static const char *const weekdays[7] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

static const char *verdict(int64_t difference) {
    uint64_t size = difference < 0 ? (uint64_t)0 - (uint64_t)difference : (uint64_t)difference;
    if (size == 0) return "exact";
    if (size <= 1000) return "within 10.00: till change";
    return size <= 5000 ? "10.00 to 50.00: recheck the payouts and storno receipts" : "over 50.00: a real gap, walk the cash path";
}

static uint32_t last_count_slot(const money_ledger_shared_ledger *ledger, int64_t up_to) {
    for (uint32_t slot = model_lines(ledger); slot > 0; slot--) {
        uint16_t line = ledger->order[slot - 1u];
        if (line >= ENTRY_SLOTS && model_line_night(ledger, line) <= up_to) return slot - 1u;
    }
    return NO_SLOT;
}

static size_t put_since(const money_ledger_shared_ledger *ledger, uint32_t slot, int64_t up_to, size_t used) {
    const money_ledger_shared_count *count = &ledger->counts[ledger->order[slot] - ENTRY_SLOTS];
    int64_t in_cents = 0;
    int64_t out_cents = 0;
    uint32_t in_entries = 0;
    uint32_t out_entries = 0;
    for (uint32_t index = slot + 1u; index < model_lines(ledger); index++) {
        const money_ledger_shared_record *record;
        uint16_t line = ledger->order[index];
        if (line >= ENTRY_SLOTS || model_line_night(ledger, line) < count->night || model_line_night(ledger, line) > up_to) continue;
        record = &ledger->entries[line];
        if ((uint32_t)line + 1u == count->correction_entry || (record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) continue;
        if (record->direction == LEDGER_SHARED_OUT) { out_cents += record->amount_cents; out_entries++; }
        else { in_cents += record->amount_cents; in_entries++; }
    }
    used = model_put(expected, used, "Since then: in ");
    used = model_cents(expected, used, in_cents);
    used = model_put(expected, used, " EUR in %u %s, out ", in_entries, in_entries == 1u ? "entry" : "entries");
    used = model_cents(expected, used, out_cents);
    return model_put(expected, used, " EUR in %u %s.\n", out_entries, out_entries == 1u ? "entry" : "entries");
}

static size_t put_last_count(const model_state *state, uint32_t slot, size_t used, char *skipped) {
    const money_ledger_shared_ledger *ledger = state->ledger;
    const money_ledger_shared_count *count = &ledger->counts[ledger->order[slot] - ENTRY_SLOTS];
    used = model_put(expected, used, "Last count: count %u of ", (unsigned)(ledger->order[slot] - ENTRY_SLOTS) + 1u);
    used = view_cash_books_model_date(expected, used, count->night);
    used = model_put(expected, used, ", counted ");
    used = model_cents(expected, used, count->counted_cents);
    used = model_put(expected, used, " EUR");
    *skipped = (count->flags & LEDGER_SHARED_COUNT_IMPORTED) != 0 ? 'i' : 'b';
    return used;
}

static size_t put_book_part(const model_state *state, uint32_t slot, size_t used) {
    const money_ledger_shared_ledger *ledger = state->ledger;
    const money_ledger_shared_count *count = &ledger->counts[ledger->order[slot] - ENTRY_SLOTS];
    int64_t book = model_balance_before(ledger, slot);
    int64_t difference = (int64_t)count->counted_cents - book;
    const money_ledger_shared_record *correction =
        count->correction_entry >= 1u && count->correction_entry <= model_entries(ledger) ? &ledger->entries[count->correction_entry - 1u] : NULL;
    used = model_put(expected, used, "; the book said ");
    used = model_cents(expected, used, book);
    used = model_put(expected, used, " before it; difference %s", difference < 0 ? "" : "+");
    used = model_cents(expected, used, difference);
    used = model_put(expected, used, " EUR (%s).", verdict(difference));
    if (correction == NULL) return model_put(expected, used, " Not booked.\n");
    return model_put(expected, used, " Booked as correction entry %u%s\n", count->correction_entry,
                     (correction->flags & LEDGER_SHARED_FLAG_VOIDED) != 0 ? ", since voided." : ".");
}

static size_t put_warning(const money_ledger_shared_ledger *ledger, size_t used) {
    uint64_t entries = LEDGER_SHARED_ENTRIES_CAP - model_entries(ledger);
    uint64_t counts = LEDGER_SHARED_COUNTS_CAP - (ledger->n_counts < LEDGER_SHARED_COUNTS_CAP ? ledger->n_counts : LEDGER_SHARED_COUNTS_CAP);
    uint64_t voids = LEDGER_SHARED_VOIDS_CAP - (ledger->n_voids < LEDGER_SHARED_VOIDS_CAP ? ledger->n_voids : LEDGER_SHARED_VOIDS_CAP);
    uint64_t pool = LEDGER_SHARED_TEXT_POOL - (ledger->pool_used < LEDGER_SHARED_TEXT_POOL ? ledger->pool_used : LEDGER_SHARED_TEXT_POOL);
    if (entries * 100u >= 6144u * 10u && counts * 100u >= 512u * 10u && voids * 100u >= 512u * 10u && pool * 100u >= 1048576u * 10u) return used;
    return model_put(expected, used, "Warning: the cash ledger is nearly full: room for %llu more entries, %llu counts, %llu voids and %llu "
                                      "bytes of text.\n",
                     (unsigned long long)entries, (unsigned long long)counts, (unsigned long long)voids, (unsigned long long)pool);
}

static size_t put_balance_line(const model_state *state, const money_answered_cash_books *answered, size_t used) {
    const money_ledger_shared_ledger *ledger = state->ledger;
    uint32_t lines = model_lines(ledger);
    if (answered->night_given == 0) {
        used = model_put(expected, used, "Book balance now: ");
        used = model_cents(expected, used, model_balance_before(ledger, lines));
        used = model_put(expected, used, " EUR; the last line is on night ");
        used = view_cash_books_model_date(expected, used, lines == 0 ? 0 : model_line_night(ledger, ledger->order[lines - 1u]));
        return model_put(expected, used, ".\n");
    }
    used = model_put(expected, used, "Book balance after night ");
    used = view_cash_books_model_date(expected, used, answered->night);
    used = model_put(expected, used, " (%s): ", weekdays[((answered->night % 7) + 7) % 7]);
    used = model_cents(expected, used, model_balance_after(ledger, answered->night));
    return model_put(expected, used, " EUR.\n");
}

static void check_whole(core_str_t text, size_t used) {
    view_cash_books_model_require(text.len == used && memcmp(text.ptr, expected, used) == 0);
}

static void check_last_count(const model_state *state, const money_answered_cash_books *answered, core_str_t text, uint32_t slot) {
    int64_t up_to = answered->night_given != 0 ? answered->night : MONEY_NIGHT_MAX;
    char kind = 0;
    size_t head = put_last_count(state, slot, put_balance_line(state, answered, 0), &kind);
    const char *found;
    size_t skipped;
    size_t used;
    view_cash_books_model_require(text.len >= head && memcmp(text.ptr, expected, head) == 0);
    found = strstr(text.ptr + head, "; the book said ");
    skipped = found == NULL ? 0 : (size_t)(found - text.ptr) - head;
    view_cash_books_model_require(found != NULL && (kind == 'i' ? skipped == strlen(", imported") : skipped > strlen(" by ")));
    used = put_since(state->ledger, slot, up_to, put_book_part(state, slot, head));
    used = put_warning(state->ledger, used);
    view_cash_books_model_require(text.len - skipped == used);
    view_cash_books_model_require(memcmp(text.ptr + head + skipped, expected + head, used - head) == 0);
}

void model_check_balance(const model_state *state, const money_answered_cash_books *answered, core_str_t text) {
    int64_t up_to = answered->night_given != 0 ? answered->night : MONEY_NIGHT_MAX;
    uint32_t slot = last_count_slot(state->ledger, up_to);
    size_t used = 0;
    if (state->ledger->n_entries == 0 && state->ledger->n_counts == 0) {
        check_whole(text, put_warning(state->ledger, model_put(expected, 0, "The cash ledger is empty: no entries and no counts.\n")));
        return;
    }
    used = put_balance_line(state, answered, 0);
    if (slot == NO_SLOT) {
        check_whole(text, put_warning(state->ledger, model_put(expected, used, "Last count: none.\n")));
        return;
    }
    check_last_count(state, answered, text, slot);
}
