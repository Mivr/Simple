#include <stdio.h>
#include <string.h>

#include "systems/money/money/ask_money/tests/ask_money_model.h"

static const char long_key_shown[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static const model_key unknown_keys[] = {
    {"\"x\"", "x"},
    {"\"k\\u0007\"", "k\x07"},
    {"\"Date\"", "Date"},
    {"\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"", long_key_shown},
};

static const model_pick nights[] = {
    {"\"2026-12-05\"", 20792, MODEL_GOOD, {0}}, {"\"2026-12-04\"", 20791, MODEL_GOOD, {0}},
    {"\"2000-01-01\"", 10957, MODEL_GOOD, {0}}, {"\"2099-12-31\"", 47481, MODEL_GOOD, {0}},
    {"\"2026-11-01\"", 20758, MODEL_GOOD, {0}}, {"\"2027-01-01\"", 20819, MODEL_GOOD, {0}},
    {"\"2027-01-02\"", 20820, MODEL_GOOD, {0}}, {"\"1999-12-31\"", 0, MODEL_WRONG, {0}},
    {"\"2100-01-01\"", 0, MODEL_WRONG, {0}},    {"\"2026-02-29\"", 0, MODEL_WRONG, {0}},
    {"7", 0, MODEL_WRONG, {0}},                 {"null", 0, MODEL_WRONG, {0}},
    {"\"2026-12-5\"", 0, MODEL_WRONG, {0}},
};

static const model_pick events[] = {
    {"\"0d000000-0000-4000-8000-000000000001\"", 0, MODEL_GOOD, {0}},
    {"\"0d000000-0000-4000-8000-000000000002\"", 0, MODEL_GOOD, {0}},
    {"\"0d000000-0000-4000-8000-000000000003\"", 0, MODEL_GOOD, {0}},
    {"\"0D000000-0000-4000-8000-000000000004\"", 0, MODEL_GOOD, {0}},
    {"\"0d000000-0000-4000-8000-000000000005\"", 0, MODEL_GOOD, {0}},
    {"\"0d000000-0000-4000-8000-000000000006\"", 0, MODEL_GOOD, {0}},
    {"\"0d000000-0000-4000-8000-0000000000a9\"", 0, MODEL_GOOD, {0}},
    {"\"0d0000000000400080000000000000001\"", 0, MODEL_WRONG, {0}},
    {"\"0d000000-0000-4000-8000-00000000000g\"", 0, MODEL_WRONG, {0}},
    {"\"0d000000x0000-4000-8000-000000000001\"", 0, MODEL_WRONG, {0}},
    {"1", 0, MODEL_WRONG, {0}},
    {"null", 0, MODEL_WRONG, {0}},
    {"\"\"", 0, MODEL_WRONG, {0}},
};

static const model_pick offsets[] = {
    {"0", 0, MODEL_GOOD, {0}},     {"62", 62, MODEL_GOOD, {0}},  {"-0", 0, MODEL_GOOD, {0}},
    {"5", 5, MODEL_GOOD, {0}},     {"63", 0, MODEL_WRONG, {0}},  {"-1", 0, MODEL_WRONG, {0}},
    {"1.0", 0, MODEL_WRONG, {0}},  {"\"1\"", 0, MODEL_WRONG, {0}}, {"null", 0, MODEL_WRONG, {0}},
};

static const model_pick euros[] = {
    {"1450", 145000, MODEL_GOOD, {0}},        {"0.07", 7, MODEL_GOOD, {0}},
    {"1000000", 100000000, MODEL_GOOD, {0}},  {"1000000.00", 100000000, MODEL_GOOD, {0}},
    {"12.5", 1250, MODEL_GOOD, {0}},          {"0", 0, MODEL_GOOD, {0}},
    {"100", 10000, MODEL_GOOD, {0}},          {"99.99", 9999, MODEL_GOOD, {0}},
    {"100.01", 10001, MODEL_GOOD, {0}},       {"60", 6000, MODEL_GOOD, {0}},
    {"40", 4000, MODEL_GOOD, {0}},            {"1000000.01", 0, MODEL_WRONG, {0}},
    {"-1", 0, MODEL_WRONG, {0}},              {"1e3", 0, MODEL_WRONG, {0}},
    {"\"5\"", 0, MODEL_WRONG, {0}},           {"null", 0, MODEL_WRONG, {0}},
    {"1.001", 0, MODEL_WRONG, {0}},           {"-0", 0, MODEL_WRONG, {0}},
    {"true", 0, MODEL_WRONG, {0}},            {"12345678", 0, MODEL_WRONG, {0}},
};

static const model_pick absent = {NULL, 0, MODEL_ABSENT, {0}};

static const int32_t range_steps[] = {-1, 0, 60, 61, 62, 63};

static char ranged_text[16];
static model_pick ranged;

static void civil_text(int64_t day, char text[16]) {
    int64_t shifted = day + 719468;
    int64_t era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    int64_t of_era = shifted - era * 146097;
    int64_t year_of_era = (of_era - of_era / 1460 + of_era / 36524 - of_era / 146096) / 365;
    int64_t of_year = of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_from_march = (5 * of_year + 2) / 153;
    int64_t month = month_from_march < 10 ? month_from_march + 3 : month_from_march - 9;
    int64_t year = year_of_era + era * 400 + (month <= 2 ? 1 : 0);
    snprintf(text, 16, "\"%04lld-%02lld-%02lld\"", (long long)year, (long long)month,
             (long long)(of_year - (153 * month_from_march + 2) / 5 + 1));
}

static const model_pick *ranged_of(int64_t day) {
    civil_text(day, ranged_text);
    ranged.json = ranged_text;
    ranged.number = day;
    ranged.shape = day >= 10957 && day <= 47481 ? MODEL_GOOD : MODEL_WRONG;
    return &ranged;
}

static const model_pick *pick(const model_pick *picks, size_t count, uint8_t selector) {
    size_t index = selector % (count + 1u);
    return index == count ? &absent : &picks[index];
}

static const model_pick *euro(uint8_t selector) {
    return pick(euros, sizeof euros / sizeof euros[0], selector);
}

static void clear(model_call *call) {
    call->unknown = NULL;
    call->date = &absent;
    call->event = &absent;
    call->from = &absent;
    call->until = &absent;
    call->offset = &absent;
    call->expected = &absent;
    call->low = &absent;
    call->high = &absent;
    call->bar = &absent;
    call->door = &absent;
}

static void choose_list(model_call *call, const uint8_t selectors[MODEL_SELECTORS]) {
    size_t night_count = sizeof nights / sizeof nights[0];
    call->date = &absent;
    call->from = pick(nights, night_count, selectors[3]);
    call->until = pick(nights, night_count, selectors[4]);
    if (selectors[11] % 2u == 0u && call->from->shape == MODEL_GOOD) {
        call->until = ranged_of(call->from->number + range_steps[selectors[4] % 6u]);
    }
    call->offset = pick(offsets, sizeof offsets / sizeof offsets[0], selectors[5]);
}

static void choose_expected(model_call *call, const uint8_t selectors[MODEL_SELECTORS]) {
    call->expected = euro(selectors[6]);
    call->low = euro(selectors[7]);
    call->high = euro(selectors[8]);
    call->bar = euro(selectors[9]);
    call->door = euro(selectors[10]);
}

void ask_money_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    clear(call);
    call->tool = (uint16_t)(tool % 3u);
    call->unknown_first = (selectors[0] & 0x80u) != 0u;
    if (selectors[0] % 16u < 4u) call->unknown = &unknown_keys[selectors[0] % 16u];
    call->date = pick(nights, sizeof nights / sizeof nights[0], selectors[1]);
    if (call->tool == MODEL_GET) {
        call->event = pick(events, sizeof events / sizeof events[0], selectors[2]);
        if ((selectors[11] & 1u) != 0u) call->date = &absent;
        return;
    }
    if (call->tool == MODEL_LIST) {
        choose_list(call, selectors);
        return;
    }
    choose_expected(call, selectors);
}

typedef struct model_writer {
    char *json;
    size_t capacity;
    size_t used;
    bool first;
} model_writer;

static void put(model_writer *writer, const char *text) {
    size_t length = strlen(text);
    if (writer->used + length >= writer->capacity) return;
    memcpy(writer->json + writer->used, text, length);
    writer->used += length;
    writer->json[writer->used] = '\0';
}

static void member_text(model_writer *writer, const char *quoted, const char *value) {
    if (!writer->first) put(writer, ",");
    writer->first = false;
    put(writer, quoted);
    put(writer, ":");
    put(writer, value);
}

static void member(model_writer *writer, const char *quoted, const model_pick *value) {
    if (value->shape != MODEL_ABSENT) member_text(writer, quoted, value->json);
}

static void unknown_member(model_writer *writer, const model_call *call, bool first) {
    if (call->unknown != NULL && call->unknown_first == first) member_text(writer, call->unknown->json, "1");
}

uint32_t ask_money_model_json(const model_call *call, char *json, size_t capacity) {
    model_writer writer = {json, capacity, 0, true};
    put(&writer, "{");
    unknown_member(&writer, call, true);
    member(&writer, "\"door\"", call->door);
    member(&writer, "\"offset\"", call->offset);
    member(&writer, "\"event_id\"", call->event);
    member(&writer, "\"to_date\"", call->until);
    member(&writer, "\"date\"", call->date);
    member(&writer, "\"from_date\"", call->from);
    member(&writer, "\"low\"", call->low);
    member(&writer, "\"expected\"", call->expected);
    member(&writer, "\"high\"", call->high);
    member(&writer, "\"bar\"", call->bar);
    unknown_member(&writer, call, false);
    put(&writer, "}");
    return (uint32_t)writer.used;
}
