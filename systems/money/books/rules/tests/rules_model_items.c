#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/rules/tests/rules_model.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

static bool model_line_before(const model_world *world, uint32_t left, uint32_t right) {
    const model_line *first = &world->lines[left - 1u], *second = &world->lines[right - 1u];
    if (first->day != second->day) return first->day < second->day;
    if (first->account != second->account) return first->account < second->account;
    if (first->seq != second->seq) return first->seq < second->seq;
    return left < right;
}

static bool model_entry_before(const model_world *world, uint32_t left, uint32_t right) {
    int32_t first = world->entries[left - 1u].night, second = world->entries[right - 1u].night;
    return first != second ? first < second : left < right;
}

static bool model_before(const model_world *world, uint8_t source, uint32_t left, uint32_t right) {
    return source == BOOKS_FROM_CASH ? model_entry_before(world, left, right) : model_line_before(world, left, right);
}

static bool model_listed(const model_world *world, const model_range *range, uint32_t ref) {
    if (range->source == BOOKS_FROM_CASH) {
        const model_entry *entry = &world->entries[ref - 1u];
        if (entry->night < range->from_day || entry->night > range->to_day || entry->outgoing == 0) return false;
        return !model_settled(world, BOOKS_MEMBER_CASH, ref);
    }
    if (range->account != 0 && world->lines[ref - 1u].account != range->account) return false;
    if (world->lines[ref - 1u].day < range->from_day || world->lines[ref - 1u].day > range->to_day) return false;
    return !model_settled(world, BOOKS_MEMBER_LINE, ref);
}

uint32_t model_items(const model_world *world, const model_range *range, uint32_t *out) {
    uint32_t count = 0, used = range->source == BOOKS_FROM_CASH ? world->n_entries : world->n_lines;
    for (uint32_t ref = 1; ref <= used; ref++) {
        uint32_t place = count;
        if (!model_listed(world, range, ref)) continue;
        while (place > 0 && model_before(world, range->source, ref, out[place - 1u])) {
            out[place] = out[place - 1u];
            place--;
        }
        out[place] = ref;
        count++;
    }
    return count;
}

void model_keep(model_item *item, const model_candidate *found, uint32_t *seen) {
    if (item->count < MODEL_KEPT) item->candidates[item->count++] = *found;
    (*seen)++;
}

bool rules_model_find(const model_world *world, model_item *item) {
    item->count = 0;
    if (item->source == BOOKS_FROM_CASH) return model_cash_rules(world, item);
    return model_bank_rules(world, item) || model_document_rules(world, item);
}

static bool model_certain(const model_item *item) {
    for (uint32_t place = 0; place < item->count; place++) {
        if (item->candidates[place].certain != 0) return true;
    }
    return false;
}

void model_tally(const model_world *world, const model_range *range, uint32_t *items, uint32_t *certain) {
    static model_item item;
    uint32_t refs[MODEL_ITEMS];
    uint32_t count = model_items(world, range, refs);
    *items = count;
    *certain = 0;
    for (uint32_t place = 0; place < count; place++) {
        item.item = refs[place];
        item.source = range->source == BOOKS_FROM_CASH ? BOOKS_FROM_CASH : BOOKS_FROM_BANK;
        if (rules_model_find(world, &item) && model_certain(&item)) (*certain)++;
    }
}

static bool model_applicable(const model_candidate *candidate) {
    if (candidate->rule == 1) return candidate->transit == 0;
    if (candidate->rule == 9) return candidate->reason == BOOKS_REASON_COUNT_DIFFERENCE;
    return candidate->rule >= 2 && candidate->rule <= 8 && candidate->rule != 6 && candidate->rule != 7;
}

int32_t model_applied(const model_item *item) {
    for (uint32_t place = 0; place < item->count; place++) {
        if (item->candidates[place].certain != 0 && model_applicable(&item->candidates[place])) return (int32_t)place;
    }
    return -1;
}
