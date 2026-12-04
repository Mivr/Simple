#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/rules/tests/rules_world.h"

static char text[WORLD_TEXT_BYTES];
static size_t used;

static void text_start(void) {
    used = 0;
    text[0] = '\0';
}

static void text_put(const char *part) {
    int written = snprintf(text + used, sizeof text - used, "%s", part);
    if (written > 0 && (size_t)written < sizeof text - used) used += (size_t)written;
}

static void text_str(core_str_t part) {
    int written = snprintf(text + used, sizeof text - used, "%.*s", (int)part.len, part.ptr == NULL ? "" : part.ptr);
    if (written > 0 && (size_t)written < sizeof text - used) used += (size_t)written;
}

static void text_number(int64_t number) {
    int written = snprintf(text + used, sizeof text - used, "%lld", (long long)number);
    if (written > 0 && (size_t)written < sizeof text - used) used += (size_t)written;
}

static void text_day(int32_t day) {
    char digits[EUTIME_DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(day, digits, sizeof digits);
    digits[length] = '\0';
    text_put(digits);
}

static void text_ids(const char *name, const uint32_t *ids, size_t count, const char *between) {
    if (count == 0) return;
    text_put(name);
    for (size_t position = 0; position < count; position++) {
        if (position > 0) text_put(between);
        text_number(ids[position]);
    }
}

static void text_reason(const rules_candidate *candidate) {
    text_put("reason ");
    text_str(recon_reason_name(candidate->reason));
    if (candidate->undocumented != 0) text_put(" ");
    if (candidate->undocumented != 0) text_str(recon_undocumented_name(candidate->undocumented));
    if (candidate->night == 0) return;
    text_put(" night ");
    text_day(candidate->night);
}

static void text_invoices(const rules_item *item, const rules_candidate *candidate) {
    uint32_t ids[RULES_LINKED_MAX];
    size_t count = rules_invoices_of(world_inputs(), item, candidate, ids);
    int64_t open = 0;
    for (size_t position = 0; position < count; position++) {
        open += rules_open(world_inputs(), BOOKS_MEMBER_INVOICE, ids[position]);
    }
    text_ids("invoices ", ids, count, "+");
    text_put(" open ");
    text_number(open);
}

static void text_what(const rules_item *item, const rules_candidate *candidate) {
    switch (candidate->kind) {
    case BOOKS_MEMBER_LINE: text_ids("line ", candidate->refs, 1, ""); return;
    case BOOKS_MEMBER_CASH: text_ids("cash ", candidate->refs, 1, ""); return;
    case BOOKS_MEMBER_REQUEST: text_ids("request ", candidate->refs, 1, ""); return;
    case BOOKS_MEMBER_INVOICE: text_invoices(item, candidate); return;
    default: text_reason(candidate); return;
    }
}

static void text_candidate(const rules_item *item, const rules_candidate *candidate) {
    uint32_t ids[RULES_MONEY_IDS_MAX];
    text_put(candidate->certain != 0 ? " certain R" : " maybe R");
    text_number(candidate->rule);
    text_put(" ");
    text_str(rules_words(world_inputs(), item, candidate));
    text_put(" = ");
    text_what(item, candidate);
    text_ids(" | lines ", ids, rules_line_ids(world_inputs(), item, candidate, ids), ",");
    text_ids(" | cash ", ids, rules_cash_ids(item, candidate, ids), ",");
    text_put(";");
}

static void text_item(rules_item *item) {
    text_put(item->source == BOOKS_FROM_CASH ? "C" : "L");
    text_number(item->item);
    text_put(":");
    if (!rules_find(world_inputs(), item)) text_put(" none");
    for (uint32_t position = 0; position < item->count; position++) text_candidate(item, &item->candidates[position]);
    text_put("\n");
}

const char *world_items(const rules_range *range) {
    rules_tally tally = {.items = 0, .certain = 0};
    rules_cursor cursor;
    rules_item item;
    text_start();
    (void)rules_tally_of(world_inputs(), range, &tally);
    text_number(tally.items);
    text_put(" items, ");
    text_number(tally.certain);
    text_put(" certain\n");
    rules_cursor_start(&cursor);
    while (rules_next_item(world_inputs(), range, &cursor, &item)) text_item(&item);
    return text;
}

const char *world_item(uint32_t item, uint8_t source) {
    rules_item held = {.item = item, .source = source};
    text_start();
    text_item(&held);
    return text;
}
