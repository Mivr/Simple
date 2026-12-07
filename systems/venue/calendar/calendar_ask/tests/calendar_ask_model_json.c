#include <string.h>

#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_model.h"

static const char fifty_six_upper[] = "SSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSS";
static const char fifty_six_lower[] = "ssssssssssssssssssssssssssssssssssssssssssssssssssssssss";

const char *const model_brand_names[MODEL_BRAND_NAMES] = {
    "Party Hall", "Garden Stage", "", "Zala \xD0\x91", "Twenty Eight Bytes Of Brand!", "Party Hall", "garden STAGE",
    "Twenty Nine Bytes Of A Brand!"};

const char *const model_series_names[MODEL_SERIES_NAMES] = {"Twin",          "twin",          "Monthly Example",
                                                            "",              "Doubled",       fifty_six_upper,
                                                            "Twin ",         "Monthly Example"};

static const model_pick limits[] = {
    {"0", NULL, 0, MODEL_WRONG, {0}},      {"1", NULL, 1, MODEL_GOOD, {0}},       {"20", NULL, 20, MODEL_GOOD, {0}},
    {"50", NULL, 50, MODEL_GOOD, {0}},     {"51", NULL, 0, MODEL_WRONG, {0}},     {"-3", NULL, 0, MODEL_WRONG, {0}},
    {"\"5\"", NULL, 0, MODEL_WRONG, {0}},  {"2.5", NULL, 0, MODEL_WRONG, {0}},    {"null", NULL, 0, MODEL_WRONG, {0}},
    {"true", NULL, 0, MODEL_WRONG, {0}},   {"-0", NULL, 0, MODEL_WRONG, {0}},     {"7", NULL, 7, MODEL_GOOD, {0}},
};

static const model_pick brands[] = {
    {"1", NULL, 0, MODEL_WRONG, {0}},
    {"null", NULL, 0, MODEL_WRONG, {0}},
    {"\"Party Hall\"", "Party Hall", 0, MODEL_TEXT, {0}},
    {"\"pARTY hALL\"", "pARTY hALL", 0, MODEL_TEXT, {0}},
    {"\"\"", "", 0, MODEL_TEXT, {0}},
    {"\"Nobody\"", "Nobody", 0, MODEL_TEXT, {0}},
    {"\"GARDEN STAGE\"", "GARDEN STAGE", 0, MODEL_TEXT, {0}},
    {"\"zala \xD0\x91\"", "zala \xD0\x91", 0, MODEL_TEXT, {0}},
    {"\"Zala \xD0\xB1\"", "Zala \xD0\xB1", 0, MODEL_TEXT, {0}},
    {"\"twenty eight bytes of brand!\"", "twenty eight bytes of brand!", 0, MODEL_TEXT, {0}},
};

static const model_pick days[] = {
    {"\"2026-12-04\"", NULL, 20791, MODEL_GOOD, {0}}, {"\"2026-12-05\"", NULL, 20792, MODEL_GOOD, {0}},
    {"\"1970-01-01\"", NULL, 0, MODEL_GOOD, {0}},     {"\"2199-12-31\"", NULL, 84005, MODEL_GOOD, {0}},
    {"\"2027-02-03\"", NULL, 20852, MODEL_GOOD, {0}}, {"\"2027-02-04\"", NULL, 20853, MODEL_GOOD, {0}},
    {"\"2026-12-03\"", NULL, 20790, MODEL_GOOD, {0}}, {"\"2026-02-29\"", NULL, 0, MODEL_WRONG, {0}},
    {"\"bad\"", NULL, 0, MODEL_WRONG, {0}},           {"\"2200-01-01\"", NULL, 0, MODEL_WRONG, {0}},
    {"7", NULL, 0, MODEL_WRONG, {0}},                 {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick series[] = {
    {"7", NULL, 0, MODEL_WRONG, {0}},
    {"null", NULL, 0, MODEL_WRONG, {0}},
    {"\"Twin\"", "Twin", 0, MODEL_TEXT, {0}},
    {"\"MONTHLY example\"", "MONTHLY example", 0, MODEL_TEXT, {0}},
    {"\"\"", "", 0, MODEL_TEXT, {0}},
    {"\"Nothing\"", "Nothing", 0, MODEL_TEXT, {0}},
    {"\"doubled\"", "doubled", 0, MODEL_TEXT, {0}},
    {"\"ssssssssssssssssssssssssssssssssssssssssssssssssssssssss\"", fifty_six_lower, 0, MODEL_TEXT, {0}},
    {"\"5e000000-0000-0000-0000-000000000001\"", "5e000000-0000-0000-0000-000000000001", 0, MODEL_TEXT, {0}},
    {"\"5E000000-0000-0000-0000-00000000000A\"", "5E000000-0000-0000-0000-00000000000A", 0, MODEL_TEXT, {0}},
    {"\"5e000000-0000-0000-0000-00000000000\"", "5e000000-0000-0000-0000-00000000000", 0, MODEL_TEXT, {0}},
    {"\"5e000000-0000-0000-0000-00000000000g\"", "5e000000-0000-0000-0000-00000000000g", 0, MODEL_TEXT, {0}},
    {"\"5e000000x0000-0000-0000-000000000001\"", "5e000000x0000-0000-0000-000000000001", 0, MODEL_TEXT, {0}},
};

static const model_pick offsets[] = {
    {"0", NULL, 0, MODEL_GOOD, {0}},       {"7", NULL, 7, MODEL_GOOD, {0}},
    {"-0", NULL, 0, MODEL_GOOD, {0}},      {"9223372036854775807", NULL, INT64_MAX, MODEL_GOOD, {0}},
    {"-1", NULL, 0, MODEL_WRONG, {0}},     {"1.5", NULL, 0, MODEL_WRONG, {0}},
    {"\"2\"", NULL, 0, MODEL_WRONG, {0}},  {"null", NULL, 0, MODEL_WRONG, {0}},
    {"9223372036854775808", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick absent = {NULL, NULL, 0, MODEL_ABSENT, {0}};

static const model_pick *pick(const model_pick *picks, size_t count, uint8_t selector) {
    size_t index = selector % (count + 1u);
    return index == count ? &absent : &picks[index];
}

static void clear(model_call *call) {
    call->limit = &absent;
    call->brand = &absent;
    call->date = &absent;
    call->from = &absent;
    call->until = &absent;
    call->series = &absent;
    call->offset = &absent;
}

void calendar_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    clear(call);
    call->tool = (uint16_t)(tool % 3u);
    call->unknown = selectors[0] % 5u == 0u;
    call->unknown_first = (selectors[0] & 8u) != 0u;
    if (call->tool == MODEL_UPCOMING) {
        call->limit = pick(limits, sizeof limits / sizeof limits[0], selectors[1]);
        call->brand = pick(brands, sizeof brands / sizeof brands[0], selectors[2]);
        return;
    }
    call->date = selectors[3] % 2u == 0u ? &absent : pick(days, sizeof days / sizeof days[0], selectors[3]);
    if (call->tool == MODEL_SERIES) return;
    call->from = pick(days, sizeof days / sizeof days[0], selectors[4]);
    call->until = pick(days, sizeof days / sizeof days[0], selectors[5]);
    call->brand = pick(brands, sizeof brands / sizeof brands[0], selectors[2]);
    call->series = pick(series, sizeof series / sizeof series[0], selectors[6]);
    call->offset = pick(offsets, sizeof offsets / sizeof offsets[0], selectors[7]);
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

static void member(model_writer *writer, const char *name, const model_pick *value) {
    if (value->shape == MODEL_ABSENT) return;
    if (!writer->first) put(writer, ",");
    writer->first = false;
    put(writer, "\"");
    put(writer, name);
    put(writer, "\":");
    put(writer, value->json);
}

static const model_pick unknown_value = {"1", NULL, 0, MODEL_GOOD, {0}};

uint32_t calendar_ask_model_json(const model_call *call, char *json, size_t capacity) {
    model_writer writer = {json, capacity, 0, true};
    put(&writer, "{");
    if (call->unknown && call->unknown_first) member(&writer, "x", &unknown_value);
    member(&writer, "limit", call->limit);
    member(&writer, "offset", call->offset);
    member(&writer, "series_id", call->series);
    member(&writer, "brand", call->brand);
    member(&writer, "to_date", call->until);
    member(&writer, "from_date", call->from);
    member(&writer, "date", call->date);
    if (call->unknown && !call->unknown_first) member(&writer, "x", &unknown_value);
    put(&writer, "}");
    return (uint32_t)writer.used;
}
