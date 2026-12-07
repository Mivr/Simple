#include "systems/money/books/ask_match/tests/ask_match_model.h"

#include <stdio.h>
#include <string.h>

static const char account_words[] = "account: give an account label or id from accounts.";

static const model_pick month_picks[] = {
    {.json = NULL}, {.json = "\"2026-10\"", .number = 20727}, {.json = "\"2099-12\"", .number = 47451},
    {.json = "\"2026-13\"", .wrong = "month: give a month as YYYY-MM."}};
static const model_pick required_month_picks[] = {
    {.json = NULL, .wrong = "month: required."}, {.json = "\"2026-11\"", .number = 20758},
    {.json = "\"2000-01\"", .number = 10957}, {.json = "\"1999-12\"", .wrong = "month: give a month as YYYY-MM."}};
static const model_pick account_picks[] = {{.json = NULL}, {.json = "\"bank-main\"", .number = 1},
                                           {.json = "\"2\"", .number = 2}, {.json = "\"3\"", .wrong = account_words},
                                           {.json = "1", .wrong = account_words}};
static const model_pick source_picks[] = {{.json = NULL, .number = BOOKS_FROM_BANK},
                                          {.json = "\"bank\"", .number = BOOKS_FROM_BANK},
                                          {.json = "\"cash\"", .number = BOOKS_FROM_CASH},
                                          {.json = "\"till\"", .wrong = "source: give bank or cash."}};
static const model_pick offset_picks[] = {{.json = NULL}, {.json = "0"}, {.json = "16384", .number = 16384},
                                          {.json = "16385", .wrong = "offset: give a whole number from 0 to 16384."}};
static const model_pick match_id_picks[] = {
    {.json = NULL, .wrong = "match_id: required."}, {.json = "1", .number = 1}, {.json = "2", .number = 2},
    {.json = "0", .wrong = "match_id: give a whole number from 1 to 16384."},
    {.json = "\"1\"", .wrong = "match_id: give a whole number from 1 to 16384."},
    {.json = "5", .wrong = "match_id: no match 5."}};
static const model_pick why_picks[] = {
    {.json = NULL, .wrong = "why: required."}, {.json = "\"wrong line\"", .number = 10},
    {.json = "\"\"", .wrong = "why: give 1 to 160 bytes of text without line breaks."},
    {.json = "7", .wrong = "why: give 1 to 160 bytes of text without line breaks."}};
static const model_pick line_id_picks[] = {{.json = NULL}, {.json = "2", .number = 2}, {.json = "16", .number = 16},
                                           {.json = "17", .number = 17, .missing = "line_id: no line 17."},
                                           {.json = "0", .wrong = "line_id: give a whole number from 1 to 16384."}};
static const model_pick statement_id_picks[] = {
    {.json = NULL}, {.json = "1", .number = 1}, {.json = "3", .number = 3, .missing = "statement_id: no statement 3."},
    {.json = "1025", .wrong = "statement_id: give a whole number from 1 to 1024."}};
static const model_pick void_reason_picks[] = {
    {.json = NULL, .wrong = "void_reason: required."}, {.json = "\"duplicate\"", .number = BOOKS_VOID_DUPLICATE},
    {.json = "\"other\"", .number = BOOKS_VOID_OTHER},
    {.json = "\"typo\"", .wrong = "void_reason: give duplicate, wrong_import or other."}};

static const model_slot suggest_slots[] = {
    {"month", month_picks, sizeof month_picks / sizeof month_picks[0], {0}},
    {"account", account_picks, sizeof account_picks / sizeof account_picks[0], {0}},
    {"source", source_picks, sizeof source_picks / sizeof source_picks[0], {0}},
    {"offset", offset_picks, sizeof offset_picks / sizeof offset_picks[0], {0}}};
static const model_slot apply_slots[] = {
    {"month", required_month_picks, sizeof required_month_picks / sizeof required_month_picks[0], {0}},
    {"account", account_picks, sizeof account_picks / sizeof account_picks[0], {0}}};
static const model_slot unmatch_slots[] = {
    {"match_id", match_id_picks, sizeof match_id_picks / sizeof match_id_picks[0], {0}},
    {"why", why_picks, sizeof why_picks / sizeof why_picks[0], {0}}};
static const model_slot void_slots[] = {
    {"line_id", line_id_picks, sizeof line_id_picks / sizeof line_id_picks[0], {0}},
    {"statement_id", statement_id_picks, sizeof statement_id_picks / sizeof statement_id_picks[0], {0}},
    {"void_reason", void_reason_picks, sizeof void_reason_picks / sizeof void_reason_picks[0], {0}}};

extern const model_slot model_match_slots[MODEL_SLOTS];

const model_tool ask_match_model_tools[MODEL_TOOLS] = {{suggest_slots, 4, {0}},
                                             {apply_slots, 2, {0}},
                                             {model_match_slots, MODEL_SLOTS, {0}},
                                             {unmatch_slots, 2, {0}},
                                             {void_slots, 3, {0}}};

void ask_match_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    const model_tool *chosen = &ask_match_model_tools[tool % MODEL_TOOLS];
    memset(call, 0, sizeof *call);
    call->tool = (uint16_t)(MODEL_FIRST_TOOL + tool % MODEL_TOOLS);
    call->unknown = selectors[0] % 16u == 0u;
    for (uint8_t slot = 0; slot < chosen->count; slot++) {
        call->picks[slot] = &chosen->slots[slot].picks[selectors[slot + 1u] % chosen->slots[slot].count];
    }
}

uint32_t ask_match_model_json(const model_call *call, char *json, size_t capacity) {
    const model_tool *tool = &ask_match_model_tools[call->tool - MODEL_FIRST_TOOL];
    size_t used = 0;
    bool first = !call->unknown;
    used += (size_t)snprintf(json, capacity, "{%s", call->unknown ? "\"bogus\":1" : "");
    for (uint8_t slot = 0; slot < tool->count && used < capacity; slot++) {
        if (call->picks[slot]->json == NULL) continue;
        used += (size_t)snprintf(json + used, capacity - used, "%s\"%s\":%s", first ? "" : ",", tool->slots[slot].name,
                                 call->picks[slot]->json);
        first = false;
    }
    if (used < capacity) used += (size_t)snprintf(json + used, capacity - used, "}");
    return used < capacity ? (uint32_t)used : 0u;
}

bool ask_match_model_given(const model_pick *pick) {
    return pick->json != NULL;
}

void ask_match_model_fail(model_run *run, const char *text) {
    if (run->failed) return;
    run->failed = true;
    (void)snprintf(run->text, sizeof run->text, "%s", text);
}

bool ask_match_model_formats(model_run *run, uint8_t from, uint8_t upto) {
    for (uint8_t slot = from; slot < upto && !run->failed; slot++) {
        if (run->call->picks[slot]->wrong != NULL) ask_match_model_fail(run, run->call->picks[slot]->wrong);
    }
    return !run->failed;
}

void ask_match_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    want->kind = kind;
    want->bytes = fixed_bytes;
    memcpy(want->payload, fixed, fixed_bytes);
}

void ask_match_model_append(model_expect *want, const void *bytes, size_t length) {
    if (want->bytes + length > sizeof want->payload) return;
    if (length > 0u) memcpy(want->payload + want->bytes, bytes, length);
    want->bytes += (uint32_t)length;
}

void ask_match_model_refused(const model_run *run) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *run->prefix;
    answered.outcome = BOOKS_OUTCOME_BAD_ARGUMENTS;
    answered.text_bytes = (uint16_t)strlen(run->text);
    ask_match_model_put(run->want, BOOKS_ANSWERED_MATCH, &answered, sizeof answered);
    ask_match_model_append(run->want, run->text, strlen(run->text));
}

static int32_t model_month_last(int32_t first) {
    return first == 20758 ? first + 29 : first + 30;
}

static void model_suggest(model_run *run) {
    books_suggest request;
    memset(&request, 0, sizeof request);
    request.call = *run->prefix;
    if (!ask_match_model_formats(run, 0, 4)) return;
    request.account = (uint8_t)run->call->picks[1]->number;
    request.source = (uint8_t)run->call->picks[2]->number;
    request.offset = (uint32_t)run->call->picks[3]->number;
    if (request.account != 0u && request.source == BOOKS_FROM_CASH) ask_match_model_fail(run, "account: not with source cash.");
    if (run->failed) return;
    request.from_day = ask_match_model_given(run->call->picks[0]) ? (int32_t)run->call->picks[0]->number : 20758;
    request.to_day = model_month_last(request.from_day);
    request.month_given = 1;
    ask_match_model_put(run->want, BOOKS_SUGGEST, &request, sizeof request);
}

static void model_apply(model_run *run) {
    books_apply_suggestions request;
    memset(&request, 0, sizeof request);
    request.call = *run->prefix;
    if (!ask_match_model_formats(run, 0, 2)) return;
    request.month_day = (int32_t)run->call->picks[0]->number;
    request.account = (uint8_t)run->call->picks[1]->number;
    ask_match_model_put(run->want, BOOKS_APPLY_SUGGESTIONS, &request, sizeof request);
}

static void model_unmatch(model_run *run) {
    books_unmatch request;
    memset(&request, 0, sizeof request);
    request.call = *run->prefix;
    if (!ask_match_model_formats(run, 0, 2)) return;
    request.match = (uint32_t)run->call->picks[0]->number;
    request.why_len = (uint16_t)run->call->picks[1]->number;
    ask_match_model_put(run->want, BOOKS_UNMATCH, &request, sizeof request);
    ask_match_model_append(run->want, "wrong line", request.why_len);
}

static void model_void_target(model_run *run, books_void *request) {
    const model_pick *line = run->call->picks[0];
    const model_pick *statement = run->call->picks[1];
    if (ask_match_model_given(line) == ask_match_model_given(statement)) {
        ask_match_model_fail(run, "give either line_id or statement_id.");
        return;
    }
    request->what = ask_match_model_given(line) ? BOOKS_VOID_LINE : BOOKS_VOID_STATEMENT;
    request->target = (uint32_t)(ask_match_model_given(line) ? line->number : statement->number);
    if (ask_match_model_given(line) && line->missing != NULL) ask_match_model_fail(run, line->missing);
    if (ask_match_model_given(statement) && statement->missing != NULL) ask_match_model_fail(run, statement->missing);
}

static void model_void(model_run *run) {
    books_void request;
    memset(&request, 0, sizeof request);
    request.call = *run->prefix;
    if (!ask_match_model_formats(run, 0, 3)) return;
    request.reason = (uint8_t)run->call->picks[2]->number;
    model_void_target(run, &request);
    if (run->failed) return;
    ask_match_model_put(run->want, BOOKS_VOID, &request, sizeof request);
}

typedef void (*model_tool_run)(model_run *run);

static const model_tool_run model_runs[MODEL_TOOLS] = {model_suggest, model_apply, model_match, model_unmatch,
                                                       model_void};

void ask_match_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want) {
    model_run run;
    memset(&run, 0, sizeof run);
    memset(want, 0, sizeof *want);
    run.call = call;
    run.prefix = prefix;
    run.want = want;
    if (call->unknown) ask_match_model_fail(&run, "unknown argument: bogus.");
    if (!run.failed) model_runs[call->tool - MODEL_FIRST_TOOL](&run);
    if (run.failed) ask_match_model_refused(&run);
}
