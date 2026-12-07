#include "systems/front/notify/notify_ask/tests/notify_ask_model.h"

static const char longest_text[] = "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                   "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx";
static const char longest_json[] = "\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                   "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"";
static const char too_long_json[] = "\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                                    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"";

static const model_pick statuses[] = {
    {"\"open\"", NULL, NOTIFY_SHOW_OPEN, MODEL_GOOD, {0}},  {"\"done\"", NULL, NOTIFY_SHOW_DONE, MODEL_GOOD, {0}},
    {"\"all\"", NULL, NOTIFY_SHOW_ALL, MODEL_GOOD, {0}},    {"\"Open\"", NULL, 0, MODEL_WRONG, {0}},
    {"1", NULL, 0, MODEL_WRONG, {0}},                       {"null", NULL, 0, MODEL_WRONG, {0}},
    {"\"\"", NULL, 0, MODEL_WRONG, {0}},                    {"\"all \"", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick days[] = {
    {"\"2026-12-01\"", NULL, 20788, MODEL_GOOD, {0}}, {"\"2000-01-01\"", NULL, 10957, MODEL_GOOD, {0}},
    {"\"2099-12-31\"", NULL, 47481, MODEL_GOOD, {0}}, {"\"2026-11-30\"", NULL, 20787, MODEL_GOOD, {0}},
    {"\"2026-08-01\"", NULL, 20666, MODEL_GOOD, {0}}, {"\"1999-12-31\"", NULL, 0, MODEL_WRONG, {0}},
    {"\"2100-01-01\"", NULL, 0, MODEL_WRONG, {0}},    {"\"2026-02-30\"", NULL, 0, MODEL_WRONG, {0}},
    {"20261201", NULL, 0, MODEL_WRONG, {0}},          {"null", NULL, 0, MODEL_WRONG, {0}},
    {"\"2026-12-1\"", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick offsets[] = {
    {"0", NULL, 0, MODEL_GOOD, {0}},        {"7", NULL, 7, MODEL_GOOD, {0}},
    {"2048", NULL, 2048, MODEL_GOOD, {0}},  {"2049", NULL, 0, MODEL_WRONG, {0}},
    {"-1", NULL, 0, MODEL_WRONG, {0}},      {"1.0", NULL, 0, MODEL_WRONG, {0}},
    {"1e2", NULL, 0, MODEL_WRONG, {0}},     {"\"3\"", NULL, 0, MODEL_WRONG, {0}},
    {"-0", NULL, 0, MODEL_WRONG, {0}},      {"99999999999", NULL, 0, MODEL_WRONG, {0}},
    {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick notifications[] = {
    {"1", NULL, 1, MODEL_GOOD, {0}},       {"2", NULL, 2, MODEL_GOOD, {0}},       {"17", NULL, 17, MODEL_GOOD, {0}},
    {"2048", NULL, 2048, MODEL_GOOD, {0}}, {"1000", NULL, 1000, MODEL_GOOD, {0}}, {"0", NULL, 0, MODEL_WRONG, {0}},
    {"2049", NULL, 0, MODEL_WRONG, {0}},   {"-1", NULL, 0, MODEL_WRONG, {0}},     {"1.0", NULL, 0, MODEL_WRONG, {0}},
    {"\"1\"", NULL, 0, MODEL_WRONG, {0}},  {"true", NULL, 0, MODEL_WRONG, {0}},   {"null", NULL, 0, MODEL_WRONG, {0}},
    {"1e0", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick notes[] = {
    {"\"x\"", "x", 0, MODEL_GOOD, {0}},
    {"\"  spaced  \"", "  spaced  ", 0, MODEL_GOOD, {0}},
    {"\"\\u0436 \\\"q\\\" \\/\"", "\xd0\xb6 \"q\" /", 0, MODEL_GOOD, {0}},
    {longest_json, longest_text, 0, MODEL_GOOD, {0}},
    {too_long_json, NULL, 0, MODEL_WRONG, {0}},
    {"\"\"", NULL, 0, MODEL_WRONG, {0}},
    {"\"a\\nb\"", NULL, 0, MODEL_WRONG, {0}},
    {"\"a\\tb\"", NULL, 0, MODEL_WRONG, {0}},
    {"\"a\\u007fb\"", NULL, 0, MODEL_WRONG, {0}},
    {"\"\\u0000\"", NULL, 0, MODEL_WRONG, {0}},
    {"5", NULL, 0, MODEL_WRONG, {0}},
    {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick absent = {NULL, NULL, 0, MODEL_ABSENT, {0}};

static const model_pick *pick(const model_pick *picks, size_t count, uint8_t selector) {
    size_t index = selector % (count + 1u);
    return index == count ? &absent : &picks[index];
}

static void drop_unused(model_call *call) {
    if (call->tool == MODEL_LIST) {
        call->notification = &absent;
        call->note = &absent;
        return;
    }
    call->status = &absent;
    call->from = &absent;
    call->until = &absent;
    call->offset = &absent;
}

void notify_ask_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    call->tool = (uint16_t)(tool % 2u);
    call->unknown = (uint8_t)(selectors[0] % 6u < 3u ? selectors[0] % 6u : 0u);
    call->unknown_first = (selectors[0] & 8u) != 0u;
    call->reversed_order = (selectors[0] & 16u) != 0u;
    call->status = pick(statuses, sizeof statuses / sizeof statuses[0], selectors[1]);
    call->from = pick(days, sizeof days / sizeof days[0], selectors[2]);
    call->until = pick(days, sizeof days / sizeof days[0], selectors[3]);
    call->offset = pick(offsets, sizeof offsets / sizeof offsets[0], selectors[4]);
    call->notification = pick(notifications, sizeof notifications / sizeof notifications[0], selectors[5]);
    call->note = pick(notes, sizeof notes / sizeof notes[0], selectors[6]);
    drop_unused(call);
}
