#include <stdio.h>
#include <string.h>

#include "systems/money/money/view_cash_books/tests/view_cash_books_model.h"

enum { ENTRY_SLOTS = 6144, LINE_BYTES = 4096, NO_SLOT = 0x7FFFFFFF };

static char expected[MODEL_TEXT_BYTES];
static char want[LINE_BYTES];

static uint32_t previous_slot(const money_ledger_shared_ledger *ledger, uint32_t slot) {
    while (slot > 0) {
        slot--;
        if (ledger->order[slot] >= ENTRY_SLOTS) return slot;
    }
    return NO_SLOT;
}

typedef struct window_sums {
    int64_t in_cents;
    int64_t out_cents;
    uint32_t entries;
    uint32_t voided;
} window_sums;

static window_sums add_window(const money_ledger_shared_ledger *ledger, uint32_t first, uint32_t slot, uint32_t left_out) {
    window_sums sums = {0, 0, 0, 0};
    for (uint32_t index = first; index < slot; index++) {
        const money_ledger_shared_record *record;
        if (ledger->order[index] >= ENTRY_SLOTS || (uint32_t)ledger->order[index] + 1u == left_out) continue;
        record = &ledger->entries[ledger->order[index]];
        if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) {
            sums.voided++;
            continue;
        }
        if (record->direction == LEDGER_SHARED_OUT) sums.out_cents += record->amount_cents;
        else sums.in_cents += record->amount_cents;
        sums.entries++;
    }
    return sums;
}

static size_t put_since(const money_ledger_shared_ledger *ledger, uint32_t slot, char *out) {
    uint32_t previous = previous_slot(ledger, slot);
    uint32_t first = previous == NO_SLOT ? 0 : previous + 1u;
    uint32_t left_out = previous == NO_SLOT ? 0 : ledger->counts[ledger->order[previous] - ENTRY_SLOTS].correction_entry;
    window_sums sums = add_window(ledger, first, slot, left_out);
    size_t used = model_put(out, 0, " | since ");
    if (previous == NO_SLOT) used = model_put(out, used, "the start: in ");
    else used = model_put(out, used, "count %u: in ", (unsigned)(ledger->order[previous] - ENTRY_SLOTS) + 1u);
    used = model_cents(out, used, sums.in_cents);
    used = model_put(out, used, ", out ");
    used = model_cents(out, used, sums.out_cents);
    used = model_put(out, used, " in %u %s", sums.entries, sums.entries == 1u ? "entry" : "entries");
    if (sums.voided > 0) used = model_put(out, used, " (%u voided)", sums.voided);
    return used;
}

static void check_count(const model_state *state, uint32_t slot, const char *line, const char *stop) {
    uint32_t count = (uint32_t)state->ledger->order[slot] - ENTRY_SLOTS;
    size_t used = view_cash_books_model_date(want, 0, state->ledger->counts[count].night);
    int64_t book = model_balance_before(state->ledger, slot);
    int64_t difference = (int64_t)state->ledger->counts[count].counted_cents - book;
    size_t since;
    used = model_put(want, used, " count %u: counted ", count + 1u);
    used = model_cents(want, used, state->ledger->counts[count].counted_cents);
    view_cash_books_model_require((size_t)(stop - line) >= used && memcmp(line, want, used) == 0);
    used = model_put(want, 0, " | book ");
    used = model_cents(want, used, book);
    used = model_put(want, used, " | difference %s", difference < 0 ? "" : "+");
    used = model_cents(want, used, difference);
    want[used] = 0;
    view_cash_books_model_require(strstr(line, want) != NULL);
    since = put_since(state->ledger, slot, want);
    view_cash_books_model_require((size_t)(stop - line) >= since && memcmp(stop - since, want, since) == 0);
}

static size_t put_header(const money_answered_cash_books *answered) {
    size_t used = model_put(expected, 0, "%u count%s from ", model_chosen.matched, model_chosen.matched == 1u ? "" : "s");
    used = view_cash_books_model_date(expected, used, answered->first_night);
    used = model_put(expected, used, " to ");
    used = view_cash_books_model_date(expected, used, answered->last_night);
    return model_put(expected, used, ". Amounts in EUR.\n");
}

static void check_empty(const money_answered_cash_books *answered, core_str_t text) {
    size_t used = model_put(expected, 0, "No counts from ");
    used = view_cash_books_model_date(expected, used, answered->first_night);
    used = model_put(expected, used, " to ");
    used = view_cash_books_model_date(expected, used, answered->last_night);
    used = model_put(expected, used, ".\n");
    view_cash_books_model_require(text.len == used && memcmp(text.ptr, expected, used) == 0);
}

static bool starts_a_line(const char *cursor, const char *end) {
    return end - cursor > 8 && cursor[0] >= '0' && cursor[0] <= '9' && cursor[4] == '-' && cursor[7] == '-';
}

typedef struct parsed {
    uint32_t shown;
    size_t end;
} parsed;

static parsed check_lines(const model_state *state, const money_answered_cash_books *answered, core_str_t text, size_t start) {
    const char *cursor = text.ptr + start;
    const char *end = text.ptr + text.len;
    uint32_t shown = 0;
    while (starts_a_line(cursor, end)) {
        const char *stop = memchr(cursor, '\n', (size_t)(end - cursor));
        view_cash_books_model_require(stop != NULL && answered->offset + (uint64_t)shown < model_chosen.matched);
        check_count(state, model_chosen.slots[answered->offset + shown], cursor, stop);
        shown++;
        cursor = stop + 1;
    }
    return (parsed){shown, (size_t)(cursor - text.ptr)};
}

static void check_cut(const money_answered_cash_books *answered, core_str_t text, size_t start, uint32_t shown) {
    uint64_t next = (uint64_t)answered->offset + shown;
    uint64_t left = model_chosen.matched > next ? model_chosen.matched - next : 0;
    size_t used = model_put(expected, 0, "%llu more %s not shown; call again with offset %llu to see them.\n", (unsigned long long)left,
                            left == 1u ? "count" : "counts", (unsigned long long)next);
    if (left == 0) {
        view_cash_books_model_require(start == text.len);
        view_cash_books_model_require(answered->offset >= model_chosen.matched || shown == model_chosen.matched - answered->offset);
        return;
    }
    view_cash_books_model_require(text.len - start == used && memcmp(text.ptr + start, expected, used) == 0);
}

void model_check_counts(const model_state *state, const money_answered_cash_books *answered, core_str_t text) {
    size_t head;
    parsed lines;
    model_pick(state, answered, false);
    if (model_chosen.matched == 0) {
        check_empty(answered, text);
        return;
    }
    head = put_header(answered);
    view_cash_books_model_require(text.len >= head && memcmp(text.ptr, expected, head) == 0);
    lines = check_lines(state, answered, text, head);
    check_cut(answered, text, lines.end, lines.shown);
}
