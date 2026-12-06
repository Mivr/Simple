#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

enum { ASK_CASH_KIND_CATEGORIES_MAX = 6 };

typedef struct ask_cash_kind_rule {
    uint8_t direction;
    uint8_t categories;
    uint8_t allowed[ASK_CASH_KIND_CATEGORIES_MAX];
} ask_cash_kind_rule;

static const ask_cash_kind_rule ask_cash_kind_rules[LEDGER_SHARED_KIND_SLOTS] = {
    {0, 0, {0}},
    {LEDGER_SHARED_IN, 1, {LEDGER_SHARED_CATEGORY_OPERATIONS}},
    {LEDGER_SHARED_OUT, 6,
     {LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_CATEGORY_SUPPLIES, LEDGER_SHARED_CATEGORY_MATERIALS,
      LEDGER_SHARED_CATEGORY_DELIVERY_HANDLING, LEDGER_SHARED_CATEGORY_SUPPLIER_DELIVERY,
      LEDGER_SHARED_CATEGORY_TRANSPORT_WASTE}},
    {LEDGER_SHARED_OUT, 1, {LEDGER_SHARED_CATEGORY_OPERATIONS}},
    {0, 3,
     {LEDGER_SHARED_CATEGORY_OWNER_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE,
      LEDGER_SHARED_CATEGORY_PASS_THROUGH}},
    {0, 1, {LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION}},
    {LEDGER_SHARED_IN, 1, {LEDGER_SHARED_CATEGORY_OPERATIONS}},
};

static void ask_cash_put_kind(core_buf_t *line, const char *before, uint8_t kind) {
    ask_cash_put(line, before);
    core_buf_put_str(line, money_ledger_shared_kind_name(kind));
}

static bool ask_cash_direction_fits(const ask_cash_run *run, const money_ledger_add *request) {
    char storage[ASK_CASH_LINE_BYTES];
    core_buf_t line;
    uint8_t fixed = ask_cash_kind_rules[request->kind].direction;
    if (fixed == 0u || fixed == request->direction) return true;
    (void)core_buf_init(&line, storage, sizeof storage);
    ask_cash_put_kind(&line, "direction: an entry of kind ", request->kind);
    ask_cash_put(&line, fixed == LEDGER_SHARED_OUT ? " is always out." : " is always in.");
    ask_cash_fail_line(run, &line);
    return false;
}

static void ask_cash_put_categories(core_buf_t *line, const ask_cash_kind_rule *rule) {
    for (uint8_t index = 0; index < rule->categories; index++) {
        if (index > 0u) ask_cash_put(line, index + 1u == rule->categories ? " or " : ", ");
        core_buf_put_str(line, money_ledger_shared_category_name(rule->allowed[index]));
    }
}

static bool ask_cash_category_fits(const ask_cash_run *run, const money_ledger_add *request) {
    char storage[ASK_CASH_LINE_BYTES];
    core_buf_t line;
    if (request->kind == LEDGER_SHARED_KIND_TRANSFER && request->category == 0u) {
        args_fail(run->reader, "category: required for kind transfer: owner_transfer, staff_advance or pass_through.");
        return false;
    }
    if (money_ledger_shared_combination_ok(request->direction, request->kind, request->category, 0)) return true;
    (void)core_buf_init(&line, storage, sizeof storage);
    ask_cash_put_kind(&line, "category: an entry of kind ", request->kind);
    ask_cash_put(&line, " takes ");
    ask_cash_put_categories(&line, &ask_cash_kind_rules[request->kind]);
    ask_cash_put(&line, ".");
    ask_cash_fail_line(run, &line);
    return false;
}

void ask_cash_combination(const ask_cash_run *run, ask_cash_draft *draft) {
    money_ledger_add *request = &draft->request;
    if (!draft->has_kind) {
        request->kind = request->direction == LEDGER_SHARED_OUT ? LEDGER_SHARED_KIND_EXPENSE : LEDGER_SHARED_KIND_INCOME;
    }
    if (!draft->has_category) request->category = money_ledger_shared_default_category(request->kind);
    if (request->kind >= LEDGER_SHARED_KIND_SLOTS) {
        args_fail(run->reader, "kind: not a known kind.");
        return;
    }
    if (!ask_cash_direction_fits(run, request) || !ask_cash_category_fits(run, request)) return;
    if (request->till != LEDGER_SHARED_TILL_NONE && request->kind != LEDGER_SHARED_KIND_INCOME) {
        args_fail(run->reader, "till: only an income entry comes from a till.");
        return;
    }
    if (!draft->has_night) request->night = run->tonight;
    (void)ask_cash_write_night_ok(run, request->night);
}
