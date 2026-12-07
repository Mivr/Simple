#include <string.h>

#include "systems/money/pos/pos_ask/tests/pos_ask_model.h"

const char *const model_group_names[MODEL_NAMES] = {
    "Cocktails", "cocktails", "5", "new-1", "", "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4", "Nope", "007", "Specials", "15"};

static const model_pick products[] = {
    {"17", NULL, 17, MODEL_GOOD, {0}},         {"\"18\"", NULL, 18, MODEL_GOOD, {0}},
    {"\"new-3\"", NULL, 4294967299u, MODEL_GOOD, {0}}, {"\"new-1\"", NULL, 4294967297u, MODEL_GOOD, {0}},
    {"4294967295", NULL, 4294967295u, MODEL_GOOD, {0}}, {"\"new-4294967295\"", NULL, 8589934591u, MODEL_GOOD, {0}},
    {"\"99\"", NULL, 99, MODEL_GOOD, {0}},     {"40", NULL, 40, MODEL_GOOD, {0}},
    {"\"31\"", NULL, 31, MODEL_GOOD, {0}},     {"\"new-9\"", NULL, 4294967305u, MODEL_GOOD, {0}},
    {"0", NULL, 0, MODEL_WRONG, {0}},          {"\"017\"", NULL, 0, MODEL_WRONG, {0}},
    {"-1", NULL, 0, MODEL_WRONG, {0}},         {"1.5", NULL, 0, MODEL_WRONG, {0}},
    {"\"new-07\"", NULL, 0, MODEL_WRONG, {0}}, {"true", NULL, 0, MODEL_WRONG, {0}},
    {"null", NULL, 0, MODEL_WRONG, {0}},       {"\"NEW-1\"", NULL, 0, MODEL_WRONG, {0}},
    {"\"\"", NULL, 0, MODEL_WRONG, {0}},       {"\"4294967296\"", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick names[] = {
    {"\"Tonic\"", "Tonic", 0, MODEL_TEXT, {0}},
    {"\" Tonic\\t\"", " Tonic\t", 0, MODEL_TEXT, {0}},
    {"\"\"", "", 0, MODEL_TEXT, {0}},
    {"\"   \"", "   ", 0, MODEL_TEXT, {0}},
    {"\"12345678901234567890123456789012345678901234567890123456\"",
     "12345678901234567890123456789012345678901234567890123456", 0, MODEL_TEXT, {0}},
    {"\"123456789012345678901234567890123456789012345678901234567\"",
     "123456789012345678901234567890123456789012345678901234567", 0, MODEL_TEXT, {0}},
    {"\"Gin\\u0001\"", "Gin\x01", 0, MODEL_TEXT, {0}},
    {"\"Gin\\u007ftonic\"", "Gin\x7ftonic", 0, MODEL_TEXT, {0}},
    {"\"a\\tb\"", "a\tb", 0, MODEL_TEXT, {0}},
    {"\"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4 \"", "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4 ", 0, MODEL_TEXT, {0}},
    {"7", NULL, 0, MODEL_WRONG, {0}},
    {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick categories[] = {
    {"\"Cocktails\"", "Cocktails", 0, MODEL_TEXT, {0}}, {"\"HOT DRINKS\"", "HOT DRINKS", 0, MODEL_TEXT, {0}},
    {"\"7\"", "7", 0, MODEL_TEXT, {0}},                 {"\"007\"", "007", 0, MODEL_TEXT, {0}},
    {"\"0\"", "0", 0, MODEL_TEXT, {0}},                 {"\"new-1\"", "new-1", 0, MODEL_TEXT, {0}},
    {"\"new-01\"", "new-01", 0, MODEL_TEXT, {0}},       {"\"new-2\"", "new-2", 0, MODEL_TEXT, {0}},
    {"\"Nope\"", "Nope", 0, MODEL_TEXT, {0}},           {"\"\"", "", 0, MODEL_TEXT, {0}},
    {"\"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\"", "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4", 0, MODEL_TEXT, {0}},
    {"\"12345678901\"", "12345678901", 0, MODEL_TEXT, {0}}, {"\"2147483649\"", "2147483649", 0, MODEL_TEXT, {0}},
    {"\"Specials\"", "Specials", 0, MODEL_TEXT, {0}},   {"\"15\"", "15", 0, MODEL_TEXT, {0}},
    {"\"5\"", "5", 0, MODEL_TEXT, {0}},                 {"\"4294967295\"", "4294967295", 0, MODEL_TEXT, {0}},
    {"5", NULL, 0, MODEL_WRONG, {0}},                   {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick euros[] = {
    {"6.5", NULL, 650, MODEL_GOOD, {0}},       {"\"6.50\"", NULL, 650, MODEL_GOOD, {0}},
    {"0", NULL, 0, MODEL_GOOD, {0}},           {"1000", NULL, 100000, MODEL_GOOD, {0}},
    {"\"0006.5\"", NULL, 650, MODEL_GOOD, {0}}, {"0.05", NULL, 5, MODEL_GOOD, {0}},
    {"1000.01", NULL, 0, MODEL_WRONG, {0}},    {"\"6,50\"", NULL, 0, MODEL_WRONG, {0}},
    {"1e2", NULL, 0, MODEL_WRONG, {0}},        {"-1", NULL, 0, MODEL_WRONG, {0}},
    {"true", NULL, 0, MODEL_WRONG, {0}},       {"\"\"", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick cents[] = {
    {"650", NULL, 650, MODEL_GOOD, {0}},     {"0", NULL, 0, MODEL_GOOD, {0}},
    {"100000", NULL, 100000, MODEL_GOOD, {0}}, {"100001", NULL, 0, MODEL_WRONG, {0}},
    {"6.5", NULL, 0, MODEL_WRONG, {0}},      {"\"650\"", NULL, 0, MODEL_WRONG, {0}},
    {"-0", NULL, 0, MODEL_WRONG, {0}},       {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick positives[] = {
    {"1", NULL, 1, MODEL_GOOD, {0}},     {"4294967295", NULL, 4294967295u, MODEL_GOOD, {0}},
    {"3", NULL, 3, MODEL_GOOD, {0}},     {"0", NULL, 0, MODEL_WRONG, {0}},
    {"-1", NULL, 0, MODEL_WRONG, {0}},   {"\"2\"", NULL, 0, MODEL_WRONG, {0}},
    {"1.0", NULL, 0, MODEL_WRONG, {0}},  {"4294967296", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick searches[] = {
    {"\"Gin\"", "Gin", 0, MODEL_TEXT, {0}},
    {"\"  \xD0\xBB\xD0\xB8\xD0\xBC \"", "  \xD0\xBB\xD0\xB8\xD0\xBC ", 0, MODEL_TEXT, {0}},
    {"\"12345678901234567890123456789012345678901234567890123456\"",
     "12345678901234567890123456789012345678901234567890123456", 0, MODEL_TEXT, {0}},
    {"\"123456789012345678901234567890123456789012345678901234567\"",
     "123456789012345678901234567890123456789012345678901234567", 0, MODEL_TEXT, {0}},
    {"\"\"", "", 0, MODEL_TEXT, {0}},
    {"\"  \"", "  ", 0, MODEL_TEXT, {0}},
    {"\"a\\u0001b\"", "a\x01" "b", 0, MODEL_TEXT, {0}},
    {"7", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick flags[] = {
    {"true", NULL, 1, MODEL_GOOD, {0}}, {"false", NULL, 0, MODEL_GOOD, {0}}, {"1", NULL, 0, MODEL_WRONG, {0}},
    {"\"true\"", NULL, 0, MODEL_WRONG, {0}}, {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick offsets[] = {
    {"0", NULL, 0, MODEL_GOOD, {0}},       {"1", NULL, 1, MODEL_GOOD, {0}},     {"256", NULL, 256, MODEL_GOOD, {0}},
    {"257", NULL, 257, MODEL_GOOD, {0}},   {"512", NULL, 512, MODEL_GOOD, {0}}, {"513", NULL, 513, MODEL_GOOD, {0}},
    {"-1", NULL, 0, MODEL_WRONG, {0}},     {"1.0", NULL, 0, MODEL_WRONG, {0}},  {"\"1\"", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick orders[] = {
    {"0", NULL, 0, MODEL_GOOD, {0}},         {"9999", NULL, 9999, MODEL_GOOD, {0}}, {"42", NULL, 42, MODEL_GOOD, {0}},
    {"10000", NULL, 10000, MODEL_GOOD, {0}}, {"-1", NULL, 0, MODEL_WRONG, {0}},     {"1.5", NULL, 0, MODEL_WRONG, {0}},
    {"\"3\"", NULL, 0, MODEL_WRONG, {0}},    {"null", NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick absent = {NULL, NULL, 0, MODEL_ABSENT, {0}};

static const model_pick *pick(const model_pick *picks, size_t count, uint8_t selector) {
    size_t index = selector % (count + count / 2u + 1u);
    return index >= count ? &absent : &picks[index];
}

static void choose_values(model_call *call, const uint8_t selectors[MODEL_SELECTORS]) {
    call->product = pick(products, sizeof products / sizeof products[0], selectors[1]);
    call->name = pick(names, sizeof names / sizeof names[0], selectors[2]);
    call->category = pick(categories, sizeof categories / sizeof categories[0], selectors[3]);
    call->price_eur = pick(euros, sizeof euros / sizeof euros[0], selectors[4]);
    call->price_cents = pick(cents, sizeof cents / sizeof cents[0], selectors[5]);
    call->tax_group = pick(positives, sizeof positives / sizeof positives[0], selectors[6]);
    call->unit = pick(positives, sizeof positives / sizeof positives[0], selectors[7]);
    call->search = pick(searches, sizeof searches / sizeof searches[0], selectors[8]);
    call->retired = pick(flags, sizeof flags / sizeof flags[0], selectors[9]);
    call->offset = pick(offsets, sizeof offsets / sizeof offsets[0], selectors[10]);
    call->order = pick(orders, sizeof orders / sizeof orders[0], selectors[11]);
}

static void keep_only(model_call *call, uint32_t used) {
    const model_pick **fields[] = {&call->product, &call->name,   &call->category, &call->price_eur,
                                   &call->price_cents, &call->tax_group, &call->unit, &call->search,
                                   &call->retired, &call->offset, &call->order};
    for (uint32_t index = 0; index < sizeof fields / sizeof fields[0]; index++) {
        if ((used & (1u << index)) == 0u) *fields[index] = &absent;
    }
}

static const uint32_t tool_fields[POS_TOOLS] = {0x384u, 0x000u, 0x07Eu, 0x01Fu, 0x001u,
                                                0x001u, 0x201u, 0x402u, 0x406u, 0x004u};

void pos_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    call->tool = (uint16_t)(tool % POS_TOOLS);
    call->unknown = selectors[0] % 7u == 0u;
    call->unknown_first = (selectors[0] & 8u) != 0u;
    choose_values(call, selectors);
    keep_only(call, tool_fields[call->tool]);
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

uint32_t pos_ask_model_json(const model_call *call, char *json, size_t capacity) {
    model_writer writer = {json, capacity, 0, true};
    put(&writer, "{");
    if (call->unknown && call->unknown_first) member(&writer, "price", &unknown_value);
    member(&writer, "order", call->order);
    member(&writer, "offset", call->offset);
    member(&writer, "include_retired", call->retired);
    member(&writer, "search", call->search);
    member(&writer, "unit", call->unit);
    member(&writer, "tax_group", call->tax_group);
    member(&writer, "price_cents", call->price_cents);
    member(&writer, "price_eur", call->price_eur);
    member(&writer, "category", call->category);
    member(&writer, "name", call->name);
    member(&writer, "product_id", call->product);
    if (call->unknown && !call->unknown_first) member(&writer, "price", &unknown_value);
    put(&writer, "}");
    return (uint32_t)writer.used;
}
