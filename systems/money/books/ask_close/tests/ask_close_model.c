#include "systems/money/books/ask_close/tests/ask_close_model.h"

#include <stdio.h>
#include <string.h>

static const char month_format[] = "month: give a month as YYYY-MM.";
static const char month_started[] = "month: give a month that has started.";

static const model_pick month_picks[] = {{.json = NULL},
                                         {.json = "\"2026-10\"", .number = 20727},
                                         {.json = "\"2026-12\"", .number = MODEL_TODAY_MONTH},
                                         {.json = "\"2099-12\"", .wrong = month_started},
                                         {.json = "\"2026-13\"", .wrong = month_format},
                                         {.json = "202611", .wrong = month_format}};
static const model_pick required_month_picks[] = {{.json = NULL, .wrong = "month: required."},
                                                  {.json = "\"2026-09\"", .number = MODEL_CLOSED_MONTH},
                                                  {.json = "\"2026-11\"", .number = MODEL_LAST_MONTH},
                                                  {.json = "\"2027-01\"", .wrong = month_started},
                                                  {.json = "\"x\"", .wrong = month_format}};
static const model_pick view_picks[] = {{.json = NULL, .number = BOOKS_VIEW_ACCOUNTING},
                                        {.json = "\"real\"", .number = BOOKS_VIEW_REAL},
                                        {.json = "\"both\"", .number = BOOKS_VIEW_BOTH},
                                        {.json = "\"cash\"", .wrong = "view: give accounting, real or both."}};
static const model_pick part_picks[] = {
    {.json = NULL, .wrong = "part: required."}, {.json = "\"cash\"", .number = BOOKS_PART_CASH},
    {.json = "\"files\"", .number = BOOKS_PART_FILES},
    {.json = "\"all\"", .wrong = "part: give manifest, files, bank_lines, fiscal, purchases or cash."}};
static const model_pick offset_picks[] = {{.json = NULL},
                                          {.json = "65535", .number = 65535},
                                          {.json = "65536", .wrong = "offset: give a whole number from 0 to 65535."},
                                          {.json = "\"1\"", .wrong = "offset: give a whole number from 0 to 65535."}};
static const model_pick reason_picks[] = {
    {.json = NULL, .wrong = "reason: required."}, {.json = "\"late slip\"", .text = "late slip"},
    {.json = "\"\"", .wrong = "reason: give 1 to 56 bytes of text without line breaks."},
    {.json = "7", .wrong = "reason: give 1 to 56 bytes of text without line breaks."}};
static const model_pick eik_picks[] = {{.json = NULL, .wrong = "eik: required."},
                                       {.json = "\"121212121\"", .text = "121212121"},
                                       {.json = "\"121212122\"", .wrong = "eik: give 9 or 13 digits of a valid EIK."}};
static const model_pick class_picks[] = {
    {.json = NULL, .wrong = "class: required."}, {.json = "\"rent\"", .number = BOOKS_CLASS_RENT},
    {.json = "\"none\"", .number = BOOKS_CLASS_NONE},
    {.json = "\"food\"", .wrong = "class: give one of stock, rent, utilities, security, services, marketing, "
                                  "equipment, fees, other or none."}};

static const model_slot month_slots[] = {
    {"month", month_picks, NULL, sizeof month_picks / sizeof month_picks[0], {0}}};
static const model_slot pnl_slots[] = {
    {"month", month_picks, NULL, sizeof month_picks / sizeof month_picks[0], {0}},
    {"view", view_picks, NULL, sizeof view_picks / sizeof view_picks[0], {0}}};
static const model_slot export_slots[] = {
    {"month", required_month_picks, NULL, sizeof required_month_picks / sizeof required_month_picks[0], {0}},
    {"part", part_picks, NULL, sizeof part_picks / sizeof part_picks[0], {0}},
    {"offset", offset_picks, NULL, sizeof offset_picks / sizeof offset_picks[0], {0}}};
static const model_slot close_slots[] = {
    {"month", required_month_picks, NULL, sizeof required_month_picks / sizeof required_month_picks[0], {0}}};
static const model_slot reopen_slots[] = {
    {"month", required_month_picks, NULL, sizeof required_month_picks / sizeof required_month_picks[0], {0}},
    {"reason", reason_picks, NULL, sizeof reason_picks / sizeof reason_picks[0], {0}}};
static const model_slot class_slots[] = {
    {"eik", eik_picks, NULL, sizeof eik_picks / sizeof eik_picks[0], {0}},
    {"class", class_picks, NULL, sizeof class_picks / sizeof class_picks[0], {0}}};

const model_tool ask_close_model_tools[MODEL_TOOLS] = {
    {month_slots, 1, {0}},         {model_confirm_slots, 7, {0}}, {month_slots, 1, {0}},
    {model_device_slots, 10, {0}}, {model_report_slots, 13, {0}}, {month_slots, 1, {0}},
    {class_slots, 2, {0}},         {pnl_slots, 2, {0}},           {export_slots, 3, {0}},
    {close_slots, 1, {0}},         {reopen_slots, 2, {0}}};

void ask_close_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    const model_tool *chosen = &ask_close_model_tools[tool % MODEL_TOOLS];
    memset(call, 0, sizeof *call);
    call->tool = (uint16_t)(MODEL_FIRST_TOOL + tool % MODEL_TOOLS);
    call->unknown = selectors[0] % 16u == 0u;
    for (uint8_t slot = 0; slot < chosen->count; slot++) {
        call->chosen[slot] = (uint8_t)(selectors[slot + 1u] % chosen->slots[slot].count);
    }
}

static const char *json_of(const model_slot *slot, uint8_t chosen) {
    return slot->figures != NULL ? slot->figures[chosen].json : slot->picks[chosen].json;
}

uint32_t ask_close_model_json(const model_call *call, char *json, size_t capacity) {
    const model_tool *tool = &ask_close_model_tools[call->tool - MODEL_FIRST_TOOL];
    size_t used = 0;
    bool first = !call->unknown;
    used += (size_t)snprintf(json, capacity, "{%s", call->unknown ? "\"bogus\":1" : "");
    for (uint8_t slot = 0; slot < tool->count && used < capacity; slot++) {
        const char *value = json_of(&tool->slots[slot], call->chosen[slot]);
        if (value == NULL) continue;
        used += (size_t)snprintf(json + used, capacity - used, "%s\"%s\":%s", first ? "" : ",", tool->slots[slot].name,
                                 value);
        first = false;
    }
    if (used < capacity) used += (size_t)snprintf(json + used, capacity - used, "}");
    return used < capacity ? (uint32_t)used : 0u;
}

const model_pick *model_picked(const model_run *run, uint8_t slot) {
    const model_tool *tool = &ask_close_model_tools[run->call->tool - MODEL_FIRST_TOOL];
    return &tool->slots[slot].picks[run->call->chosen[slot]];
}

bool ask_close_model_given(const model_run *run, uint8_t slot) {
    return model_picked(run, slot)->json != NULL;
}

void ask_close_model_fail(model_run *run, const char *text) {
    if (run->failed) return;
    run->failed = true;
    (void)snprintf(run->text, sizeof run->text, "%s", text);
}

bool model_formats(model_run *run, uint8_t from, uint8_t upto) {
    for (uint8_t slot = from; slot < upto && !run->failed; slot++) {
        if (model_picked(run, slot)->wrong != NULL) ask_close_model_fail(run, model_picked(run, slot)->wrong);
    }
    return !run->failed;
}

void ask_close_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    want->kind = kind;
    want->bytes = fixed_bytes;
    memcpy(want->payload, fixed, fixed_bytes);
}

void ask_close_model_append(model_expect *want, const void *bytes, size_t length) {
    if (want->bytes + length > sizeof want->payload) return;
    if (length > 0u) memcpy(want->payload + want->bytes, bytes, length);
    want->bytes += (uint32_t)length;
}

uint16_t model_answer_kind(uint16_t tool) {
    static const uint16_t kinds[MODEL_TOOLS] = {BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_DEVICES,
                                                BOOKS_ANSWERED_DEVICES, BOOKS_ANSWERED_DEVICES, BOOKS_ANSWERED_DEVICES,
                                                BOOKS_ANSWERED_PNL,     BOOKS_ANSWERED_PNL,     BOOKS_ANSWERED_EXPORT,
                                                BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_STATUS};
    return kinds[tool - MODEL_FIRST_TOOL];
}

void model_answer(const model_run *run, const books_answered *answered, const char *tail, size_t length) {
    books_answered complete = *answered;
    complete.call = *run->prefix;
    complete.text_bytes = (uint16_t)length;
    ask_close_model_put(run->want, model_answer_kind(run->call->tool), &complete, sizeof complete);
    ask_close_model_append(run->want, tail, length);
}

static books_answered model_blank(uint8_t outcome) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = outcome;
    return answered;
}

static int32_t model_month(const model_run *run, uint8_t slot, int32_t absent) {
    return ask_close_model_given(run, slot) ? (int32_t)model_picked(run, slot)->number : absent;
}

static void model_month_read(model_run *run) {
    books_answered answered = model_blank(BOOKS_OUTCOME_READ);
    bool devices = run->call->tool == MODEL_FIRST_TOOL + 2u;
    if (!model_formats(run, 0, 1)) return;
    answered.month_day = model_month(run, 0, devices ? MODEL_TODAY_MONTH : MODEL_LAST_MONTH);
    answered.month_given = ask_close_model_given(run, 0) ? 1u : 0u;
    model_answer(run, &answered, NULL, 0);
}

static void model_pnl(model_run *run) {
    books_answered answered = model_blank(BOOKS_OUTCOME_READ);
    if (!model_formats(run, 0, 2)) return;
    answered.month_day = model_month(run, 0, MODEL_LAST_MONTH);
    answered.month_given = ask_close_model_given(run, 0) ? 1u : 0u;
    answered.view = (uint8_t)model_picked(run, 1)->number;
    model_answer(run, &answered, NULL, 0);
}

static void model_export(model_run *run) {
    books_answered answered = model_blank(BOOKS_OUTCOME_READ);
    if (!model_formats(run, 0, 3)) return;
    answered.month_day = model_month(run, 0, 0);
    answered.month_given = 1;
    answered.part = (uint8_t)model_picked(run, 1)->number;
    answered.offset = (uint32_t)model_picked(run, 2)->number;
    if (answered.month_day != MODEL_CLOSED_MONTH) {
        answered.outcome = BOOKS_OUTCOME_REFUSED;
        answered.reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    }
    model_answer(run, &answered, NULL, 0);
}

static void model_close(model_run *run) {
    books_monthend_close request;
    memset(&request, 0, sizeof request);
    if (!model_formats(run, 0, 1)) return;
    request.call = *run->prefix;
    request.month_day = model_month(run, 0, 0);
    ask_close_model_put(run->want, BOOKS_MONTHEND_CLOSE, &request, sizeof request);
}

static void model_reopen(model_run *run) {
    books_monthend_reopen request;
    books_answered answered = model_blank(BOOKS_OUTCOME_REFUSED);
    const char *reason = NULL;
    if (!model_formats(run, 0, 2)) return;
    reason = model_picked(run, 1)->text;
    memset(&request, 0, sizeof request);
    request.call = *run->prefix;
    request.month_day = model_month(run, 0, 0);
    request.reason_len = (uint8_t)strlen(reason);
    memcpy(request.reason, reason, request.reason_len);
    if (request.month_day == MODEL_CLOSED_MONTH) {
        ask_close_model_put(run->want, BOOKS_MONTHEND_REOPEN, &request, sizeof request);
        return;
    }
    answered.reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    answered.month_day = request.month_day;
    model_answer(run, &answered, reason, request.reason_len);
}

static void model_class(model_run *run) {
    books_monthend_set_supplier_class request;
    const char *eik = NULL;
    memset(&request, 0, sizeof request);
    if (!model_formats(run, 0, 2)) return;
    eik = model_picked(run, 0)->text;
    request.call = *run->prefix;
    request.supplier_class = (uint8_t)model_picked(run, 1)->number;
    request.eik_len = (uint8_t)strlen(eik);
    memcpy(request.eik, eik, request.eik_len);
    ask_close_model_put(run->want, BOOKS_MONTHEND_SET_SUPPLIER_CLASS, &request, sizeof request);
}

typedef void (*model_tool_run)(model_run *run);

static const model_tool_run model_runs[MODEL_TOOLS] = {model_month_read, ask_close_model_confirm, model_month_read,
                                                       ask_close_model_device,     ask_close_model_report,  model_month_read,
                                                       model_class,      model_pnl,     model_export,
                                                       model_close,      model_reopen};

void ask_close_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want) {
    model_run run;
    memset(&run, 0, sizeof run);
    memset(want, 0, sizeof *want);
    run.call = call;
    run.prefix = prefix;
    run.want = want;
    if (call->unknown) ask_close_model_fail(&run, "unknown argument: bogus.");
    if (!run.failed) model_runs[call->tool - MODEL_FIRST_TOOL](&run);
    if (!run.failed) return;
    books_answered answered = model_blank(BOOKS_OUTCOME_BAD_ARGUMENTS);
    model_answer(&run, &answered, run.text, strlen(run.text));
}
