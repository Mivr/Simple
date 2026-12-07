#include "systems/money/books/ask_match/tests/ask_match_model.h"

#include <stdio.h>
#include <string.h>

enum {
    SLOT_LINES = 0,
    SLOT_CASH = 1,
    SLOT_INVOICES = 2,
    SLOT_REQUESTS = 3,
    SLOT_AMOUNTS = 4,
    SLOT_REASON = 5,
    SLOT_CLASS = 6,
    SLOT_NIGHT = 7,
    SLOT_PAYEE = 8,
    SLOT_NOTE = 9,
    SLOT_EACH = 10,
    PLAN_MOST = 32,
    REASON_NAMES = 13
};

static const char amounts_words[] =
    "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
    "invoice:<id>, request:<id> or reason.";
static const char payee_words[] = "payee: give a person id or email from people.";
static const char note_words[] = "note: give 1 to 160 bytes of text without line breaks.";

static const model_pick line_picks[] = {
    {.json = NULL}, {.json = "[]"}, {.json = "[1]", .first = 1, .count = 1}, {.json = "[2,3]", .first = 2, .count = 2},
    {.json = "[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16]", .first = 1, .count = 16},
    {.json = "[17]", .first = 17, .count = 1, .missing = "line_ids: no line 17."},
    {.json = "[1,1]", .wrong = "line_ids: give at most 16 different ids."},
    {.json = "\"1\"", .wrong = "line_ids: give at most 16 different ids."},
    {.json = "[0]", .wrong = "line_ids: give at most 16 different ids."}};
static const model_pick cash_picks[] = {
    {.json = NULL}, {.json = "[]"}, {.json = "[1]", .first = 1, .count = 1}, {.json = "[4,5]", .first = 4, .count = 2},
    {.json = "[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16]", .first = 1, .count = 16},
    {.json = "[17]", .first = 17, .count = 1, .missing = "cash_ids: no cash entry 17."},
    {.json = "[6145]", .wrong = "cash_ids: give at most 16 different ids."}};
static const model_pick invoice_picks[] = {
    {.json = NULL}, {.json = "[1]", .first = 1, .count = 1}, {.json = "[3]", .first = 3, .count = 1},
    {.json = "[2,3]", .first = 2, .count = 2},
    {.json = "[21]", .first = 21, .count = 1, .missing = "invoice_ids: no invoice 21."},
    {.json = "[1,1]", .wrong = "invoice_ids: give at most 16 different ids."}};
static const model_pick request_picks[] = {
    {.json = NULL}, {.json = "[]"}, {.json = "[1]", .first = 1, .count = 1}, {.json = "[2]", .first = 2, .count = 1},
    {.json = "[1,2]", .first = 1, .count = 2},
    {.json = "[3]", .first = 3, .count = 1, .missing = "request_ids: no request 3."},
    {.json = "[1,2,3,4,5]", .wrong = "request_ids: give at most 4 different ids."}};
static const model_pick amounts_picks[] = {
    {.json = NULL},
    {.json = "{\"line:1\":1.25}", .count = 1, .pairs = {{BOOKS_MEMBER_LINE, {0}, 1, 125, "line:1"}}},
    {.json = "{\"reason\":2.5}", .count = 1, .pairs = {{BOOKS_MEMBER_REASON, {0}, 0, 250, "reason"}}},
    {.json = "{\"cash:4\":3,\"invoice:3\":0.1}",
     .count = 2,
     .pairs = {{BOOKS_MEMBER_CASH, {0}, 4, 300, "cash:4"}, {BOOKS_MEMBER_INVOICE, {0}, 3, 10, "invoice:3"}}},
    {.json = "{\"request:1\":1,\"line:2\":1000000}",
     .count = 2,
     .pairs = {{BOOKS_MEMBER_REQUEST, {0}, 1, 100, "request:1"}, {BOOKS_MEMBER_LINE, {0}, 2, 100000000, "line:2"}}},
    {.json = "{\"line:01\":1}", .wrong = amounts_words},
    {.json = "{\"cash:1\":0}", .wrong = amounts_words},
    {.json = "[]", .wrong = amounts_words},
    {.json = "{\"x\":1}", .wrong = amounts_words},
    {.json = "{\"line:2\":-1}", .wrong = amounts_words}};
static const model_pick reason_picks[] = {
    {.json = NULL}, {.json = "\"fee\"", .number = BOOKS_REASON_FEE},
    {.json = "\"card_income\"", .number = BOOKS_REASON_CARD_INCOME},
    {.json = "\"salary\"", .number = BOOKS_REASON_SALARY},
    {.json = "\"own_transfer\"", .number = BOOKS_REASON_OWN_TRANSFER},
    {.json = "\"undocumented\"", .number = BOOKS_REASON_UNDOCUMENTED},
    {.json = "\"other\"", .number = BOOKS_REASON_OTHER},
    {.json = "\"gift\"",
     .wrong = "reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, "
              "vat, other_tax or count_difference."}};
static const model_pick class_picks[] = {{.json = NULL},
                                         {.json = "\"shift_pay\"", .number = BOOKS_UNDOCUMENTED_SHIFT_PAY},
                                         {.json = "\"purchase\"", .number = BOOKS_UNDOCUMENTED_PURCHASE},
                                         {.json = "\"all\"", .wrong = "class: give shift_pay, purchase or other."}};
static const model_pick night_picks[] = {
    {.json = NULL}, {.json = "\"2026-11-03\"", .number = 20760},
    {.json = "\"1999-12-31\"", .wrong = "night: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."}};
static const model_pick payee_picks[] = {{.json = NULL},
                                         {.json = "1", .number = 1},
                                         {.json = "\"pay@example.test\"", .number = 1},
                                         {.json = "77", .wrong = payee_words},
                                         {.json = "\"\"", .wrong = payee_words},
                                         {.json = "true", .wrong = payee_words}};
static const model_pick note_picks[] = {
    {.json = NULL}, {.json = "\"why\"", .number = 3}, {.json = "\"\"", .wrong = note_words},
    {.json = "\"a\\nb\"", .wrong = note_words}};
static const model_pick each_picks[] = {{.json = NULL},
                                        {.json = "true", .number = 1},
                                        {.json = "false"},
                                        {.json = "\"yes\"", .wrong = "each: give true or false."}};

const model_slot model_match_slots[MODEL_SLOTS] = {
    {"line_ids", line_picks, sizeof line_picks / sizeof line_picks[0], {0}},
    {"cash_ids", cash_picks, sizeof cash_picks / sizeof cash_picks[0], {0}},
    {"invoice_ids", invoice_picks, sizeof invoice_picks / sizeof invoice_picks[0], {0}},
    {"request_ids", request_picks, sizeof request_picks / sizeof request_picks[0], {0}},
    {"amounts", amounts_picks, sizeof amounts_picks / sizeof amounts_picks[0], {0}},
    {"reason", reason_picks, sizeof reason_picks / sizeof reason_picks[0], {0}},
    {"class", class_picks, sizeof class_picks / sizeof class_picks[0], {0}},
    {"night", night_picks, sizeof night_picks / sizeof night_picks[0], {0}},
    {"payee", payee_picks, sizeof payee_picks / sizeof payee_picks[0], {0}},
    {"note", note_picks, sizeof note_picks / sizeof note_picks[0], {0}},
    {"each", each_picks, sizeof each_picks / sizeof each_picks[0], {0}}};

static const char *const reason_names[REASON_NAMES] = {
    "", "fee", "card_income", "salary", "contributions", "owner", "own_transfer", "refund", "undocumented", "other",
    "vat", "other_tax", "count_difference"};

static const uint8_t list_kinds[4] = {BOOKS_MEMBER_LINE, BOOKS_MEMBER_CASH, BOOKS_MEMBER_INVOICE, BOOKS_MEMBER_REQUEST};

typedef struct model_plan {
    books_match request;
    books_match_member members[MODEL_MEMBERS];
    uint32_t count;
    bool full;
    uint8_t reserved[3];
} model_plan;

static uint32_t listed(const model_run *run, uint8_t slot) {
    return ask_match_model_given(run->call->picks[slot]) ? run->call->picks[slot]->count : 0u;
}

static void money_given(model_run *run) {
    if (listed(run, SLOT_LINES) == 0u && listed(run, SLOT_CASH) == 0u) {
        ask_match_model_fail(run, "line_ids: give line_ids or cash_ids.");
    }
}

static void all_exist(model_run *run) {
    for (uint8_t slot = SLOT_LINES; slot <= SLOT_REQUESTS && !run->failed; slot++) {
        const model_pick *pick = run->call->picks[slot];
        if (ask_match_model_given(pick) && pick->missing != NULL) ask_match_model_fail(run, pick->missing);
    }
}

static books_match_member *planned(model_plan *plan, uint8_t kind, uint32_t ref) {
    for (uint32_t index = 0; index < plan->count && index < MODEL_MEMBERS; index++) {
        if (plan->members[index].kind == kind && plan->members[index].ref == ref) return &plan->members[index];
    }
    return NULL;
}

static void add(model_plan *plan, uint8_t kind, uint32_t ref) {
    if (plan->count >= PLAN_MOST) {
        plan->full = true;
        return;
    }
    plan->members[plan->count].kind = kind;
    plan->members[plan->count].ref = ref;
    plan->count++;
}

static void add_list(const model_run *run, model_plan *plan, uint8_t slot) {
    const model_pick *pick = run->call->picks[slot];
    for (uint32_t index = 0; index < listed(run, slot); index++) add(plan, list_kinds[slot], pick->first + index);
}

static void add_linked(model_plan *plan, uint32_t request) {
    uint32_t first = request == 1u ? 3u : MODEL_FIRST_OF_TWO;
    uint32_t last = request == 1u ? 4u : MODEL_INVOICES;
    for (uint32_t invoice = first; invoice <= last; invoice++) {
        if (planned(plan, BOOKS_MEMBER_INVOICE, invoice) == NULL) add(plan, BOOKS_MEMBER_INVOICE, invoice);
    }
}

static void build(model_run *run, model_plan *plan) {
    const model_pick *requests = run->call->picks[SLOT_REQUESTS];
    add_list(run, plan, SLOT_LINES);
    add_list(run, plan, SLOT_CASH);
    add_list(run, plan, SLOT_INVOICES);
    for (uint32_t index = 0; index < listed(run, SLOT_REQUESTS); index++) add_linked(plan, requests->first + index);
    add_list(run, plan, SLOT_REQUESTS);
    if (plan->request.reason != 0u && plan->count >= PLAN_MOST) plan->full = true;
    if (plan->full) ask_match_model_fail(run, "line_ids: a match holds at most 32 items.");
}

static bool shift_pay(const books_match *request) {
    return request->reason == BOOKS_REASON_UNDOCUMENTED && request->undocumented == BOOKS_UNDOCUMENTED_SHIFT_PAY;
}

static bool note_allowed(uint8_t reason) {
    return reason == BOOKS_REASON_OTHER || reason == BOOKS_REASON_OWNER || reason == BOOKS_REASON_OWN_TRANSFER ||
           reason == BOOKS_REASON_REFUND || reason == BOOKS_REASON_UNDOCUMENTED;
}

static void note_rule(model_run *run, const books_match *request) {
    char text[MODEL_TEXT_CAP];
    if (request->note_len == 0u || note_allowed(request->reason)) return;
    if (request->reason == 0u) {
        ask_match_model_fail(run, "note: not without a reason.");
        return;
    }
    (void)snprintf(text, sizeof text, "note: not with reason %s.", reason_names[request->reason % REASON_NAMES]);
    ask_match_model_fail(run, text);
}

static bool class_rule(model_run *run, const books_match *request) {
    if (request->undocumented != 0u && request->reason != BOOKS_REASON_UNDOCUMENTED) {
        ask_match_model_fail(run, "class: only with reason undocumented.");
    } else if (request->reason == BOOKS_REASON_UNDOCUMENTED && request->undocumented == 0u) {
        ask_match_model_fail(run, "class: required with reason undocumented.");
    }
    return !run->failed;
}

static void why_rules(model_run *run, const books_match *request) {
    if (!class_rule(run, request)) return;
    if (request->night != 0 && request->reason != BOOKS_REASON_CARD_INCOME && !shift_pay(request)) {
        ask_match_model_fail(run, "night: only with card_income or shift_pay.");
    } else if (request->payee != 0u && request->reason != BOOKS_REASON_SALARY && !shift_pay(request)) {
        ask_match_model_fail(run, "payee: only with shift_pay or salary.");
    } else {
        note_rule(run, request);
    }
}

static void each_rule(model_run *run, const books_match *request) {
    bool documents = listed(run, SLOT_INVOICES) > 0u || listed(run, SLOT_REQUESTS) > 0u;
    if (request->each == 0u || (request->reason != 0u && !documents)) return;
    ask_match_model_fail(run, "each: give a reason and no invoice or request with each.");
}

static void amounts_named(model_run *run, model_plan *plan) {
    const model_pick *amounts = run->call->picks[SLOT_AMOUNTS];
    char text[MODEL_TEXT_CAP];
    for (uint32_t index = 0; ask_match_model_given(amounts) && index < amounts->count && !run->failed; index++) {
        const model_pair *pair = &amounts->pairs[index];
        books_match_member *member = planned(plan, pair->kind, pair->ref);
        if (pair->kind == BOOKS_MEMBER_REASON && plan->request.reason != 0u) {
            plan->request.reason_cents = pair->cents;
            plan->request.reason_cents_given = 1;
            continue;
        }
        if (pair->kind != BOOKS_MEMBER_REASON && member != NULL) {
            member->amount_cents = pair->cents;
            member->amount_given = 1;
            continue;
        }
        (void)snprintf(text, sizeof text, "amounts: %s is not an item of this match.", pair->key);
        ask_match_model_fail(run, text);
    }
}

static void why_fields(const model_run *run, books_match *request) {
    request->reason = (uint8_t)run->call->picks[SLOT_REASON]->number;
    request->undocumented = (uint8_t)run->call->picks[SLOT_CLASS]->number;
    request->night = (int32_t)run->call->picks[SLOT_NIGHT]->number;
    request->payee = (uint32_t)run->call->picks[SLOT_PAYEE]->number;
    request->note_len = (uint8_t)run->call->picks[SLOT_NOTE]->number;
    memcpy(request->note, "why", request->note_len);
    request->each = (uint8_t)run->call->picks[SLOT_EACH]->number;
}

static model_plan plan_space;

void model_match(model_run *run) {
    model_plan *plan = &plan_space;
    memset(plan, 0, sizeof *plan);
    plan->request.call = *run->prefix;
    if (!ask_match_model_formats(run, 0, MODEL_SLOTS)) return;
    why_fields(run, &plan->request);
    money_given(run);
    if (!run->failed) all_exist(run);
    if (!run->failed) build(run, plan);
    if (!run->failed) why_rules(run, &plan->request);
    if (!run->failed) each_rule(run, &plan->request);
    if (!run->failed) amounts_named(run, plan);
    if (run->failed) return;
    plan->request.member_count = (uint8_t)plan->count;
    ask_match_model_put(run->want, BOOKS_MATCH, &plan->request, sizeof plan->request);
    ask_match_model_append(run->want, plan->members, plan->count * sizeof plan->members[0]);
}
