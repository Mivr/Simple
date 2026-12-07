#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/rules/tests/rules_model.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

static const bool model_fee_named[MODEL_TEXTS] = {false, true, true, false, false, false};

static int64_t model_gap(int32_t first, int32_t second) {
    return first > second ? (int64_t)first - second : (int64_t)second - first;
}

static model_candidate model_made(uint8_t rule, uint8_t kind) {
    model_candidate made;
    memset(&made, 0, sizeof made);
    made.rule = rule;
    made.kind = kind;
    return made;
}

static bool model_side(const model_world *world, uint32_t mine, uint32_t other) {
    const model_line *line = &world->lines[mine - 1u], *held = &world->lines[other - 1u];
    if (held->account == line->account || held->voided != 0 || model_gap(held->day, line->day) > 3) return false;
    if (model_settled(world, BOOKS_MEMBER_LINE, other)) return false;
    return model_open(world, BOOKS_MEMBER_LINE, other) == -model_open(world, BOOKS_MEMBER_LINE, mine);
}

static uint32_t model_sides(const model_world *world, uint32_t mine) {
    uint32_t seen = 0;
    for (uint32_t other = 1; other <= world->n_lines; other++) {
        if (model_side(world, mine, other)) seen++;
    }
    return seen;
}

static bool model_transit(const model_line *line, model_item *item) {
    model_candidate found = model_made(1, BOOKS_MEMBER_REASON);
    uint32_t seen = 0;
    int32_t last = eutime_month_next(eutime_month_first(line->day)) - 3;
    if (line->kind != 5 && line->kind != 6 && line->kind != 7) return false;
    if (line->day < last) return false;
    found.reason = BOOKS_REASON_OWN_TRANSFER;
    found.transit = 1;
    model_keep(item, &found, &seen);
    return true;
}

static bool model_own_transfer(const model_world *world, model_item *item) {
    model_candidate found = model_made(1, BOOKS_MEMBER_LINE);
    uint32_t seen = 0;
    for (uint32_t other = 1; other <= world->n_lines; other++) {
        if (!model_side(world, item->item, other)) continue;
        found.refs[0] = other;
        found.ref_count = 1;
        model_keep(item, &found, &seen);
    }
    if (seen == 0) return model_transit(&world->lines[item->item - 1u], item);
    item->candidates[0].certain = seen == 1 && model_sides(world, item->candidates[0].refs[0]) == 1 ? 1 : 0;
    return true;
}

static bool model_cash_side(const model_world *world, uint32_t mine, uint32_t entry) {
    const model_entry *held = &world->entries[entry - 1u];
    if (held->kind != LEDGER_SHARED_KIND_TRANSFER || held->voided != 0) return false;
    if (model_gap(held->night, world->lines[mine - 1u].day) > 3) return false;
    if (model_settled(world, BOOKS_MEMBER_CASH, entry)) return false;
    return model_open(world, BOOKS_MEMBER_CASH, entry) == -model_open(world, BOOKS_MEMBER_LINE, mine);
}

static bool model_cash_movement(const model_world *world, model_item *item) {
    model_candidate found = model_made(2, BOOKS_MEMBER_CASH);
    uint32_t seen = 0;
    for (uint32_t entry = 1; entry <= world->n_entries; entry++) {
        if (!model_cash_side(world, item->item, entry)) continue;
        found.refs[0] = entry;
        found.ref_count = 1;
        found.certain = 0;
        model_keep(item, &found, &seen);
    }
    for (uint32_t place = 0; place < item->count; place++) item->candidates[place].certain = seen == 1 ? 1 : 0;
    return seen > 0;
}

static bool model_fee_row(const model_world *world, model_item *item) {
    const model_line *line = &world->lines[item->item - 1u];
    model_candidate found = model_made(3, BOOKS_MEMBER_REASON);
    int64_t open = model_open(world, BOOKS_MEMBER_LINE, item->item);
    uint32_t seen = 0;
    if (open >= 0) return false;
    if (line->kind != 2 && (open < -500 || !model_fee_named[line->reference])) return false;
    found.reason = BOOKS_REASON_FEE;
    found.certain = line->kind == 2 ? 1 : 0;
    model_keep(item, &found, &seen);
    return true;
}

static bool model_card(const model_world *world, model_item *item) {
    const model_line *line = &world->lines[item->item - 1u];
    model_candidate found = model_made(4, BOOKS_MEMBER_REASON);
    uint32_t seen = 0;
    if (world->account_kind[line->account - 1u] != BOOKS_ACCOUNT_ACQUIRER_WALLET || line->kind != 1) return false;
    if (model_open(world, BOOKS_MEMBER_LINE, item->item) <= 0) return false;
    found.reason = BOOKS_REASON_CARD_INCOME;
    found.night = line->day == INT32_MIN ? INT32_MIN : line->day - 1;
    if (line->aggregate != 0 && line->value_day != 0) found.night = line->value_day;
    found.certain = 1;
    model_keep(item, &found, &seen);
    return true;
}

bool model_bank_rules(const model_world *world, model_item *item) {
    if (model_own_transfer(world, item) || model_cash_movement(world, item)) return true;
    return model_fee_row(world, item) || model_card(world, item);
}

static bool model_linked_sum(const model_world *world, uint32_t entry) {
    uint32_t linked[MODEL_LINKED];
    size_t count = model_linked(world, 2, entry, linked);
    int64_t sum = 0, open = 0;
    if (count == 0 || count > MODEL_LINKED) return false;
    for (size_t place = 0; place < count; place++) {
        if (!model_invoice_open(world, linked[place], &open) || !rules_model_add(sum, open, &sum)) return false;
    }
    return sum == -model_open(world, BOOKS_MEMBER_CASH, entry);
}

static bool model_cash_only(const model_world *world, model_item *item) {
    const model_entry *entry = &world->entries[item->item - 1u];
    model_candidate found = model_made(9, BOOKS_MEMBER_REASON);
    uint32_t seen = 0;
    found.reason = BOOKS_REASON_COUNT_DIFFERENCE;
    found.certain = 1;
    if (entry->kind != LEDGER_SHARED_KIND_CORRECTION) {
        if (entry->category != LEDGER_SHARED_CATEGORY_STAFF_ADVANCE) return false;
        if (model_linked(world, 2, item->item, NULL) != 0) return false;
        found.reason = BOOKS_REASON_UNDOCUMENTED;
        found.undocumented = BOOKS_UNDOCUMENTED_SHIFT_PAY;
        found.night = entry->night;
        found.certain = 0;
    }
    model_keep(item, &found, &seen);
    return true;
}

bool model_cash_rules(const model_world *world, model_item *item) {
    model_candidate found = model_made(8, BOOKS_MEMBER_INVOICE);
    uint32_t seen = 0;
    if (!model_linked_sum(world, item->item)) return model_cash_only(world, item);
    found.certain = 1;
    model_keep(item, &found, &seen);
    return true;
}
