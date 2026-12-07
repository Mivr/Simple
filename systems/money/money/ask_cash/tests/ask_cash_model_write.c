#include <string.h>

#include "systems/money/money/ask_cash/tests/ask_cash_model.h"

enum { ENTRY_MOST = 6144, AMOUNT_MOST = 2000000, KINDS = 7 };

typedef struct model_draft {
    money_ledger_add request;
    const char *counterparty;
    size_t counterparty_len;
    const char *note;
    size_t note_len;
    bool has_night;
    bool has_kind;
    bool has_category;
    bool before;
} model_draft;

typedef struct model_text_rule {
    uint8_t key;
    const char *missing;
    const char *rule;
    size_t low;
    size_t high;
} model_text_rule;

typedef struct model_kind_rule {
    uint8_t direction;
    uint8_t count;
    uint8_t categories[6];
} model_kind_rule;

static const model_kind_rule kind_rules[KINDS] = {
    {0, 0, {0}}, {1, 1, {1}}, {2, 6, {1, 2, 3, 4, 5, 6}}, {2, 1, {1}}, {0, 3, {8, 7, 9}}, {0, 1, {10}}, {1, 1, {1}},
};

static const char *const category_names[11] = {"",
                                                "operations",
                                                "supplies",
                                                "materials",
                                                "delivery_handling",
                                                "supplier_delivery",
                                                "transport_waste",
                                                "staff_advance",
                                                "owner_transfer",
                                                "pass_through",
                                                "count_reconciliation"};

static const model_text_rule counterparty_rule = {
    KEY_COUNTERPARTY, "counterparty: required.",
    "counterparty: give 1 to 32 bytes of text without line breaks (about 16 Cyrillic or 32 Latin letters).", 1, 32};
static const model_text_rule note_rule = {KEY_NOTE, "note: required.",
                                          "note: give 1 to 768 bytes of text without line breaks.", 1, 768};
static const model_text_rule reason_rule = {
    KEY_REASON, "reason: required.",
    "reason: give 1 to 52 bytes of text without line breaks (about 26 Cyrillic or 52 Latin letters).", 1, 52};

static const char amount_rule[] =
    "amount: give euro as a number from 0.01 to 20000 with at most two decimals, for example 45.50.";

static bool text_of(model_run *run, const model_text_rule *rule, bool needed, const char **text) {
    const model_pick *pick = model_value(run, rule->key);
    if (pick->shape == MODEL_ABSENT) {
        if (needed) ask_cash_model_fail(run, rule->missing);
        return false;
    }
    if (pick->shape == MODEL_WRONG || !model_text_fits(pick->text, rule->low, rule->high)) {
        ask_cash_model_fail(run, rule->rule);
        return false;
    }
    *text = pick->text;
    return true;
}

static bool entry_id(model_run *run, uint8_t key, bool needed, uint32_t *entry) {
    const model_pick *pick = model_value(run, key);
    const char *name = key == KEY_REPLACES ? "replaces_entry_id" : "entry_id";
    static model_line line;
    model_start(&line);
    ask_cash_model_put(&line, name);
    if (pick->shape == MODEL_ABSENT && needed) ask_cash_model_put(&line, ": required.");
    else if (pick->shape == MODEL_ABSENT) return false;
    else if (pick->shape == MODEL_WRONG || pick->number < 1 || pick->number > ENTRY_MOST) {
        ask_cash_model_put(&line, ": give a whole number from 1 to 6144.");
    } else if (money_ledger_shared_entry(run->world->ledger, (uint32_t)pick->number) == NULL) {
        ask_cash_model_put(&line, ": no entry ");
        ask_cash_model_put_u64(&line, (uint64_t)pick->number);
        ask_cash_model_put(&line, " in the cash ledger.");
    } else {
        *entry = (uint32_t)pick->number;
        return true;
    }
    model_fail_line(run, &line);
    return false;
}

static void copy_replaced(model_run *run, uint32_t replaces, model_draft *draft) {
    const money_ledger_shared_ledger *ledger = run->world->ledger;
    const money_ledger_shared_record *old = money_ledger_shared_entry(ledger, replaces);
    core_str_t counterparty = money_ledger_shared_counterparty(ledger, replaces);
    core_str_t note = money_ledger_shared_note(ledger, replaces);
    draft->request = (money_ledger_add){.night = old->night, .amount_cents = old->amount_cents, .replaces = replaces,
                                        .direction = old->direction, .kind = old->kind, .category = old->category,
                                        .till = old->till};
    draft->has_night = true;
    draft->has_kind = true;
    draft->has_category = true;
    draft->counterparty = counterparty.ptr;
    draft->counterparty_len = counterparty.len < 32u ? counterparty.len : 32u;
    if (!money_ledger_shared_note_complete(ledger, replaces) || note.len > 768u) return;
    draft->note = note.ptr;
    draft->note_len = note.len;
}

static void amount_of(model_run *run, model_draft *draft, bool needed) {
    const model_pick *pick = model_value(run, KEY_AMOUNT);
    if (pick->shape == MODEL_ABSENT && needed) ask_cash_model_fail(run, "amount: required.");
    if (pick->shape == MODEL_ABSENT) return;
    if (pick->shape == MODEL_GOOD && pick->number >= 1 && pick->number <= AMOUNT_MOST) {
        draft->request.amount_cents = (int32_t)pick->number;
        return;
    }
    ask_cash_model_fail(run, amount_rule);
}

static void texts_of(model_run *run, model_draft *draft, bool needed) {
    const char *text = NULL;
    if (text_of(run, &counterparty_rule, needed, &text)) {
        draft->counterparty = text;
        draft->counterparty_len = strlen(text);
    }
    if (text_of(run, &note_rule, needed, &text)) {
        draft->note = text;
        draft->note_len = strlen(text);
    }
}

static void fields(model_run *run, model_draft *draft) {
    bool needed = draft->request.replaces == 0u;
    bool given = false;
    if (!model_word(run, KEY_DIRECTION, &draft->request.direction) && needed &&
        model_value(run, KEY_DIRECTION)->shape == MODEL_ABSENT) {
        ask_cash_model_fail(run, "direction: required.");
    }
    amount_of(run, draft, needed);
    texts_of(run, draft, needed);
    int32_t night = model_write_night(run, NULL, &given);
    if (given) draft->request.night = night;
    draft->has_night = draft->has_night || given;
    draft->has_kind = model_word(run, KEY_KIND, &draft->request.kind) || draft->has_kind;
    draft->has_category = model_word(run, KEY_CATEGORY, &draft->request.category) || draft->has_category;
    (void)model_word(run, KEY_TILL, &draft->request.till);
    draft->before = model_flag(run, KEY_BEFORE, false);
}

static uint8_t default_category(uint8_t kind) {
    if (kind == 5u) return 10u;
    return kind == 0u || kind == 4u || kind >= KINDS ? 0u : 1u;
}

static bool category_allowed(const money_ledger_add *request) {
    const model_kind_rule *rule = &kind_rules[request->kind];
    bool direction_ok = request->direction == 1u || request->direction == 2u;
    if (request->kind == 0u || !direction_ok || (rule->direction != 0u && rule->direction != request->direction)) {
        return false;
    }
    for (uint8_t index = 0; index < rule->count; index++) {
        if (rule->categories[index] == request->category) return true;
    }
    return false;
}

static void category_text(model_run *run, const money_ledger_add *request) {
    const model_kind_rule *rule = &kind_rules[request->kind];
    static model_line line;
    model_start(&line);
    ask_cash_model_put(&line, "category: an entry of kind ");
    ask_cash_model_put(&line, model_kind_name(request->kind));
    ask_cash_model_put(&line, " takes ");
    for (uint8_t index = 0; index < rule->count; index++) {
        if (index > 0u) ask_cash_model_put(&line, index + 1u == rule->count ? " or " : ", ");
        ask_cash_model_put(&line, category_names[rule->categories[index]]);
    }
    ask_cash_model_put(&line, ".");
    model_fail_line(run, &line);
}

static bool direction_fits(model_run *run, const money_ledger_add *request) {
    uint8_t fixed = kind_rules[request->kind].direction;
    static model_line line;
    if (fixed == 0u || fixed == request->direction) return true;
    model_start(&line);
    ask_cash_model_put(&line, "direction: an entry of kind ");
    ask_cash_model_put(&line, model_kind_name(request->kind));
    ask_cash_model_put(&line, fixed == 2u ? " is always out." : " is always in.");
    model_fail_line(run, &line);
    return false;
}

static bool kind_fits(model_run *run, const money_ledger_add *request) {
    if (request->kind >= KINDS) {
        ask_cash_model_fail(run, "kind: not a known kind.");
        return false;
    }
    if (!direction_fits(run, request)) return false;
    if (request->kind == 4u && request->category == 0u) {
        ask_cash_model_fail(run, "category: required for kind transfer: owner_transfer, staff_advance or pass_through.");
        return false;
    }
    if (category_allowed(request)) return true;
    category_text(run, request);
    return false;
}

static void combination(model_run *run, model_draft *draft) {
    money_ledger_add *request = &draft->request;
    if (run->failed) return;
    if (!draft->has_kind) request->kind = request->direction == 2u ? 2u : 1u;
    if (!draft->has_category) request->category = default_category(request->kind);
    if (!kind_fits(run, request)) return;
    if (request->till != 0u && request->kind != 1u) {
        ask_cash_model_fail(run, "till: only an income entry comes from a till.");
        return;
    }
    if (!draft->has_night) request->night = run->tonight;
    (void)model_write_night_ok(run, request->night);
}

static void send_add(model_run *run, const model_draft *draft) {
    money_ledger_add request = draft->request;
    request.call = *run->prefix;
    request.counterparty_bytes = (uint16_t)draft->counterparty_len;
    request.note_bytes = (uint16_t)draft->note_len;
    request.flags = draft->before ? 2u : 0u;
    model_emit(run, MONEY_LEDGER_ADD, &request, sizeof request);
    model_emit_tail(run, draft->counterparty, draft->counterparty_len);
    model_emit_tail(run, draft->note, draft->note_len);
}

void ask_cash_model_add(model_run *run) {
    model_draft draft;
    uint32_t replaces = 0;
    memset(&draft, 0, sizeof draft);
    if (run->call->unknown) ask_cash_model_fail(run, "unknown argument: x.");
    if (entry_id(run, KEY_REPLACES, false, &replaces) && !run->failed) copy_replaced(run, replaces, &draft);
    fields(run, &draft);
    combination(run, &draft);
    if (run->failed) ask_cash_model_refuse(run);
    else send_add(run, &draft);
}

void model_void(model_run *run) {
    money_ledger_void request = {.call = *run->prefix};
    const char *reason = "";
    if (run->call->unknown) ask_cash_model_fail(run, "unknown argument: x.");
    (void)entry_id(run, KEY_ENTRY, true, &request.entry);
    (void)text_of(run, &reason_rule, true, &reason);
    request.flags = model_flag(run, KEY_BEFORE, false) ? 2u : 0u;
    request.reason_bytes = (uint8_t)strlen(reason);
    if (run->failed) {
        ask_cash_model_refuse(run);
        return;
    }
    model_emit(run, MONEY_LEDGER_VOID, &request, sizeof request);
    model_emit_tail(run, reason, strlen(reason));
}

void model_book(model_run *run, const model_booking *booking) {
    model_draft draft = {.request = {.night = booking->night, .amount_cents = (int32_t)booking->cash, .direction = 1,
                                     .kind = 1, .category = 1, .till = 3},
                         .counterparty = "POS cash", .counterparty_len = 8, .note = booking->note,
                         .note_len = booking->note_len, .before = booking->before};
    send_add(run, &draft);
}
