#include <string.h>

#include "systems/money/money/ask_cash/tests/ask_cash_model.h"

enum { LONG_BYTES = 1024, TOOL_KEYS = 10 };

static const char *const key_names[MODEL_KEYS] = {
    "from_date", "to_date",  "date",          "kind",         "category", "direction", "offset",
    "amount",    "counterparty", "note",      "till",         "replaces_entry_id",     "before_count",
    "entry_id",  "reason",   "pieces",        "coins",        "total",    "book_difference"};

static const uint8_t tool_keys[8][TOOL_KEYS] = {
    {KEY_FROM, KEY_TO, KEY_KIND, KEY_CATEGORY, KEY_DIRECTION, KEY_OFFSET, MODEL_KEYS},
    {KEY_DATE, MODEL_KEYS},
    {KEY_FROM, KEY_TO, KEY_OFFSET, MODEL_KEYS},
    {KEY_FROM, KEY_TO, KEY_OFFSET, MODEL_KEYS},
    {KEY_DIRECTION, KEY_AMOUNT, KEY_COUNTERPARTY, KEY_NOTE, KEY_DATE, KEY_KIND, KEY_CATEGORY, KEY_TILL, KEY_REPLACES,
     KEY_BEFORE},
    {KEY_ENTRY, KEY_REASON, KEY_BEFORE, MODEL_KEYS},
    {KEY_DATE, KEY_PIECES, KEY_COINS, KEY_TOTAL, KEY_SETTLE, KEY_NOTE, MODEL_KEYS},
    {KEY_DATE, KEY_BEFORE, MODEL_KEYS},
};

static char wide_counterparty_json[LONG_BYTES];
static char wide_counterparty[LONG_BYTES];
static char wider_counterparty_json[LONG_BYTES];
static char wider_counterparty[LONG_BYTES];
static char long_note_json[LONG_BYTES];
static char long_note[LONG_BYTES];
static char longer_note_json[LONG_BYTES];
static char longer_note[LONG_BYTES];
static char wide_reason_json[LONG_BYTES];
static char wide_reason[LONG_BYTES];

static const uint16_t two_hundreds[9] = {0, 0, 2, 0, 0, 0, 0, 0, 0};
static const uint16_t fifties_and_five[9] = {0, 0, 0, 2, 0, 0, 1, 0, 0};
static const uint16_t too_many_fives[9] = {201, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint16_t just_above[9] = {199, 2, 1, 0, 0, 0, 0, 0, 0};
static const uint16_t one_euro[9] = {0, 0, 0, 0, 0, 0, 0, 0, 1};
static const uint16_t most_fives[9] = {9999, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint16_t no_pieces[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};

static const model_pick days[] = {
    {"\"2026-12-06\"", NULL, NULL, 20793, MODEL_GOOD, {0}}, {"\"2026-12-05\"", NULL, NULL, 20792, MODEL_GOOD, {0}},
    {"\"2026-12-03\"", NULL, NULL, 20790, MODEL_GOOD, {0}}, {"\"2026-12-01\"", NULL, NULL, 20788, MODEL_GOOD, {0}},
    {"\"2026-12-07\"", NULL, NULL, 20794, MODEL_GOOD, {0}}, {"\"2025-12-05\"", NULL, NULL, 20427, MODEL_GOOD, {0}},
    {"\"2025-12-06\"", NULL, NULL, 20428, MODEL_GOOD, {0}}, {"\"2000-01-01\"", NULL, NULL, 10957, MODEL_GOOD, {0}},
    {"\"2099-12-31\"", NULL, NULL, 47481, MODEL_GOOD, {0}}, {"\"2026-13-01\"", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"\"2026-02-30\"", NULL, NULL, 0, MODEL_WRONG, {0}},    {"\"1999-12-31\"", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"\"2100-01-01\"", NULL, NULL, 0, MODEL_WRONG, {0}},    {"\"7 Dec\"", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"20261204", NULL, NULL, 0, MODEL_WRONG, {0}},          {"null", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick offsets[] = {
    {"0", NULL, NULL, 0, MODEL_GOOD, {0}},       {"1", NULL, NULL, 1, MODEL_GOOD, {0}},
    {"366", NULL, NULL, 366, MODEL_GOOD, {0}},   {"367", NULL, NULL, 367, MODEL_GOOD, {0}},
    {"512", NULL, NULL, 512, MODEL_GOOD, {0}},   {"513", NULL, NULL, 513, MODEL_GOOD, {0}},
    {"6656", NULL, NULL, 6656, MODEL_GOOD, {0}}, {"6657", NULL, NULL, 6657, MODEL_GOOD, {0}},
    {"-1", NULL, NULL, 0, MODEL_WRONG, {0}},     {"1.5", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"\"3\"", NULL, NULL, 0, MODEL_WRONG, {0}},  {"true", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"1e2", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick kinds[] = {
    {"\"income\"", "income", NULL, 0, MODEL_GOOD, {0}},       {"\"expense\"", "expense", NULL, 0, MODEL_GOOD, {0}},
    {"\"refund\"", "refund", NULL, 0, MODEL_GOOD, {0}},       {"\"transfer\"", "transfer", NULL, 0, MODEL_GOOD, {0}},
    {"\"correction\"", "correction", NULL, 0, MODEL_GOOD, {0}}, {"\"opening\"", "opening", NULL, 0, MODEL_GOOD, {0}},
    {"\"salary\"", "salary", NULL, 0, MODEL_GOOD, {0}},       {"\"\"", "", NULL, 0, MODEL_GOOD, {0}},
    {"1", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick categories[] = {
    {"\"operations\"", "operations", NULL, 0, MODEL_GOOD, {0}},
    {"\"supplies\"", "supplies", NULL, 0, MODEL_GOOD, {0}},
    {"\"transport_waste\"", "transport_waste", NULL, 0, MODEL_GOOD, {0}},
    {"\"staff_advance\"", "staff_advance", NULL, 0, MODEL_GOOD, {0}},
    {"\"owner_transfer\"", "owner_transfer", NULL, 0, MODEL_GOOD, {0}},
    {"\"pass_through\"", "pass_through", NULL, 0, MODEL_GOOD, {0}},
    {"\"count_reconciliation\"", "count_reconciliation", NULL, 0, MODEL_GOOD, {0}},
    {"\"Supplies\"", "Supplies", NULL, 0, MODEL_GOOD, {0}},
    {"null", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick directions[] = {
    {"\"in\"", "in", NULL, 0, MODEL_GOOD, {0}},
    {"\"out\"", "out", NULL, 0, MODEL_GOOD, {0}},
    {"\"sideways\"", "sideways", NULL, 0, MODEL_GOOD, {0}},
    {"1", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick tills[] = {
    {"\"door\"", "door", NULL, 0, MODEL_GOOD, {0}},
    {"\"bar\"", "bar", NULL, 0, MODEL_GOOD, {0}},
    {"\"kitchen\"", "kitchen", NULL, 0, MODEL_GOOD, {0}},
    {"true", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick euros[] = {
    {"45", NULL, NULL, 4500, MODEL_GOOD, {0}},           {"0.01", NULL, NULL, 1, MODEL_GOOD, {0}},
    {"20000", NULL, NULL, 2000000, MODEL_GOOD, {0}},     {"20000.01", NULL, NULL, 2000001, MODEL_GOOD, {0}},
    {"0", NULL, NULL, 0, MODEL_GOOD, {0}},               {"0.5", NULL, NULL, 50, MODEL_GOOD, {0}},
    {"0.05", NULL, NULL, 5, MODEL_GOOD, {0}},            {"1", NULL, NULL, 100, MODEL_GOOD, {0}},
    {"150", NULL, NULL, 15000, MODEL_GOOD, {0}},         {"200", NULL, NULL, 20000, MODEL_GOOD, {0}},
    {"100000", NULL, NULL, 10000000, MODEL_GOOD, {0}},   {"100000.01", NULL, NULL, 10000001, MODEL_GOOD, {0}},
    {"12.3", NULL, NULL, 1230, MODEL_GOOD, {0}},         {"-5", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"\"45\"", NULL, NULL, 0, MODEL_WRONG, {0}},         {"1e2", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"45.505", NULL, NULL, 0, MODEL_WRONG, {0}},         {"null", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick counterparties[] = {
    {"\"Shop\"", "Shop", NULL, 0, MODEL_GOOD, {0}},
    {"\"Door till\"", "Door till", NULL, 0, MODEL_GOOD, {0}},
    {"\"\"", "", NULL, 0, MODEL_GOOD, {0}},
    {"\"a\\nb\"", "a\nb", NULL, 0, MODEL_GOOD, {0}},
    {wide_counterparty_json, wide_counterparty, NULL, 0, MODEL_GOOD, {0}},
    {wider_counterparty_json, wider_counterparty, NULL, 0, MODEL_GOOD, {0}},
    {"7", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick notes[] = {
    {"\"tape\"", "tape", NULL, 0, MODEL_GOOD, {0}},
    {"\"\"", "", NULL, 0, MODEL_GOOD, {0}},
    {"\"a\\tb\"", "a\tb", NULL, 0, MODEL_GOOD, {0}},
    {"\"\\u007f\"", "\x7f", NULL, 0, MODEL_GOOD, {0}},
    {long_note_json, long_note, NULL, 0, MODEL_GOOD, {0}},
    {longer_note_json, longer_note, NULL, 0, MODEL_GOOD, {0}},
    {"null", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick reasons[] = {
    {"\"x\"", "x", NULL, 0, MODEL_GOOD, {0}},
    {"\"typo\"", "typo", NULL, 0, MODEL_GOOD, {0}},
    {"\"\"", "", NULL, 0, MODEL_GOOD, {0}},
    {"\"\\u0007\"", "\x07", NULL, 0, MODEL_GOOD, {0}},
    {wide_reason_json, wide_reason, NULL, 0, MODEL_GOOD, {0}},
    {"5", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick entries[] = {
    {"1", NULL, NULL, 1, MODEL_GOOD, {0}},       {"2", NULL, NULL, 2, MODEL_GOOD, {0}},
    {"3", NULL, NULL, 3, MODEL_GOOD, {0}},       {"5", NULL, NULL, 5, MODEL_GOOD, {0}},
    {"99", NULL, NULL, 99, MODEL_GOOD, {0}},     {"6144", NULL, NULL, 6144, MODEL_GOOD, {0}},
    {"0", NULL, NULL, 0, MODEL_GOOD, {0}},       {"6145", NULL, NULL, 6145, MODEL_GOOD, {0}},
    {"\"1\"", NULL, NULL, 0, MODEL_WRONG, {0}},  {"1.0", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"-1", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick flags[] = {
    {"true", NULL, NULL, 1, MODEL_GOOD, {0}},     {"false", NULL, NULL, 0, MODEL_GOOD, {0}},
    {"\"yes\"", NULL, NULL, 0, MODEL_WRONG, {0}}, {"1", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"null", NULL, NULL, 0, MODEL_WRONG, {0}},
};

static const model_pick pieces[] = {
    {"{\"100\":2}", NULL, two_hundreds, 0, MODEL_GOOD, {0}},
    {"{\"50\":2,\"5\":1}", NULL, fifties_and_five, 0, MODEL_GOOD, {0}},
    {"{\"500\":201}", NULL, too_many_fives, 0, MODEL_GOOD, {0}},
    {"{\"500\":199,\"200\":2,\"100\":1}", NULL, just_above, 0, MODEL_GOOD, {0}},
    {"{\"1\":1}", NULL, one_euro, 0, MODEL_GOOD, {0}},
    {"{\"500\":9999}", NULL, most_fives, 0, MODEL_GOOD, {0}},
    {"{}", NULL, no_pieces, 0, MODEL_GOOD, {0}},
    {"[1]", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"{\"3\":1}", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"{\"100\":10000}", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"{\"0100\":1}", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"{\"100\":-1}", NULL, NULL, 0, MODEL_WRONG, {0}},
    {"7", NULL, NULL, 0, MODEL_WRONG, {0}},
};

typedef struct model_table {
    const model_pick *picks;
    size_t count;
} model_table;

static const model_table tables[MODEL_KEYS] = {
    {days, sizeof days / sizeof days[0]},
    {days, sizeof days / sizeof days[0]},
    {days, sizeof days / sizeof days[0]},
    {kinds, sizeof kinds / sizeof kinds[0]},
    {categories, sizeof categories / sizeof categories[0]},
    {directions, sizeof directions / sizeof directions[0]},
    {offsets, sizeof offsets / sizeof offsets[0]},
    {euros, sizeof euros / sizeof euros[0]},
    {counterparties, sizeof counterparties / sizeof counterparties[0]},
    {notes, sizeof notes / sizeof notes[0]},
    {tills, sizeof tills / sizeof tills[0]},
    {entries, sizeof entries / sizeof entries[0]},
    {flags, sizeof flags / sizeof flags[0]},
    {entries, sizeof entries / sizeof entries[0]},
    {reasons, sizeof reasons / sizeof reasons[0]},
    {pieces, sizeof pieces / sizeof pieces[0]},
    {euros, sizeof euros / sizeof euros[0]},
    {euros, sizeof euros / sizeof euros[0]},
    {flags, sizeof flags / sizeof flags[0]},
};

static const model_pick absent = {NULL, NULL, NULL, 0, MODEL_ABSENT, {0}};

static void repeat_into(char *text, char *json, const char *piece, uint32_t times) {
    size_t length = strlen(piece);
    text[0] = '\0';
    for (uint32_t index = 0; index < times; index++) memcpy(text + index * length, piece, length + 1u);
    json[0] = '"';
    memcpy(json + 1, text, times * length);
    json[1u + times * length] = '"';
    json[2u + times * length] = '\0';
}

static void fill_long_texts(void) {
    static bool filled;
    if (filled) return;
    filled = true;
    repeat_into(wide_counterparty, wide_counterparty_json, "\xD0\x94", 16);
    repeat_into(wider_counterparty, wider_counterparty_json, "\xD0\x96", 17);
    repeat_into(long_note, long_note_json, "\xD0\x96", 384);
    repeat_into(longer_note, longer_note_json, "n", 769);
    repeat_into(wide_reason, wide_reason_json, "\xD0\x96", 26);
}

static void thin_replacement(model_call *call, const uint8_t selectors[MODEL_SELECTORS]) {
    for (uint8_t key = 0; key < MODEL_KEYS; key++) {
        if (key != KEY_REPLACES && selectors[key] % 4u != 1u) call->values[key] = &absent;
    }
}

void ask_cash_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    const uint8_t *keys = NULL;
    fill_long_texts();
    call->tool = (uint16_t)(MONEY_TOOL_LIST_CASH_LEDGER + tool % 8u);
    call->unknown = selectors[MODEL_KEYS] % 11u == 0u;
    call->unknown_first = (selectors[MODEL_KEYS] & 16u) != 0u;
    for (uint8_t key = 0; key < MODEL_KEYS; key++) call->values[key] = &absent;
    keys = tool_keys[tool % 8u];
    for (uint8_t index = 0; index < TOOL_KEYS && keys[index] != MODEL_KEYS; index++) {
        uint8_t key = keys[index];
        uint8_t selector = selectors[key];
        if (selector % (call->tool == MONEY_TOOL_ADD_CASH_ENTRY && key != KEY_REPLACES ? 2u : 5u) == 0u) continue;
        call->values[key] = &tables[key].picks[(selector / 5u) % tables[key].count];
    }
    if (call->tool == MONEY_TOOL_ADD_CASH_ENTRY && call->values[KEY_REPLACES] != &absent) thin_replacement(call, selectors);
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

static void member(model_writer *writer, const char *name, const char *value) {
    if (!writer->first) put(writer, ",");
    writer->first = false;
    put(writer, "\"");
    put(writer, name);
    put(writer, "\":");
    put(writer, value);
}

uint32_t ask_cash_model_json(const model_call *call, char *json, size_t capacity) {
    model_writer writer = {json, capacity, 0, true};
    put(&writer, "{");
    if (call->unknown && call->unknown_first) member(&writer, "x", "1");
    for (uint8_t key = 0; key < MODEL_KEYS; key++) {
        if (call->values[key]->shape != MODEL_ABSENT) member(&writer, key_names[key], call->values[key]->json);
    }
    if (call->unknown && !call->unknown_first) member(&writer, "x", "1");
    put(&writer, "}");
    return (uint32_t)writer.used;
}
