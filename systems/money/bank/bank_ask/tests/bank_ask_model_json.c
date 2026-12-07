#include <stdio.h>
#include <string.h>

#include "systems/money/bank/bank_ask/tests/bank_ask_model.h"

static const char long_key_shown[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static const model_key unknown_keys[] = {
    {"\"x\"", "x"},
    {"\"k\\u0007\"", "k?"},
    {"\"Date\"", "Date"},
    {"\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"", long_key_shown},
    {"\"nights\"", "nights"},
};

static const int32_t day_steps[] = {0, -1, 1, -6, 6, -61, -62, 61, 62, 366, -366, 367, -367};

static const model_pick fixed_days[] = {
    {"\"2000-01-01\"", 10957, NULL, MODEL_GOOD, {0}}, {"\"2099-12-31\"", 47481, NULL, MODEL_GOOD, {0}},
    {"\"2026-11-24\"", 20781, NULL, MODEL_GOOD, {0}}, {"\"1999-12-31\"", 0, NULL, MODEL_WRONG, {0}},
    {"\"2100-01-01\"", 0, NULL, MODEL_WRONG, {0}},    {"\"2026-02-29\"", 0, NULL, MODEL_WRONG, {0}},
    {"20261130", 0, NULL, MODEL_WRONG, {0}},          {"null", 0, NULL, MODEL_WRONG, {0}},
    {"\"2026-11-30T12:00\"", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick card_offsets[] = {
    {"0", 0, NULL, MODEL_GOOD, {0}},        {"1024", 1024, NULL, MODEL_GOOD, {0}}, {"7", 7, NULL, MODEL_GOOD, {0}},
    {"1025", 0, NULL, MODEL_WRONG, {0}},    {"-1", 0, NULL, MODEL_WRONG, {0}},     {"1.5", 0, NULL, MODEL_WRONG, {0}},
    {"\"1\"", 0, NULL, MODEL_WRONG, {0}},   {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick list_offsets[] = {
    {"0", 0, NULL, MODEL_GOOD, {0}},     {"50", 50, NULL, MODEL_GOOD, {0}}, {"2048", 2048, NULL, MODEL_GOOD, {0}},
    {"2049", 0, NULL, MODEL_WRONG, {0}}, {"-1", 0, NULL, MODEL_WRONG, {0}}, {"\"1\"", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick archived_picks[] = {
    {"true", 1, NULL, MODEL_GOOD, {0}},     {"false", 0, NULL, MODEL_GOOD, {0}}, {"\"true\"", 0, NULL, MODEL_WRONG, {0}},
    {"1", 0, NULL, MODEL_WRONG, {0}},       {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick payees[] = {
    {"\"3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d\"", 1, "3b1f0c2e8a474d55b0c12e3f4a5b6c7d", MODEL_GOOD, {0}},
    {"\"9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f\"", 2, "9d2e4f601a2b4c3d8e9f0a1b2c3d4e5f", MODEL_GOOD, {0}},
    {"\"00000000-0000-4000-8000-000000000001\"", 0, "00000000000040008000000000000001", MODEL_GOOD, {0}},
    {"\"3b1f0c2e\"", 0, NULL, MODEL_WRONG, {0}},
    {"5", 0, NULL, MODEL_WRONG, {0}},
    {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick ibans[] = {
    {"\"BG95EXMP12341012345678\"", 0, "BG95EXMP12341012345678", MODEL_GOOD, {0}},
    {"\"bg73 test 5678 1098 7654 32\"", 0, "BG73TEST56781098765432", MODEL_GOOD, {0}},
    {"\"BG15XMPL98765432109876\"", 0, "BG15XMPL98765432109876", MODEL_GOOD, {0}},
    {"\"BG95EXMP12341012345679\"", 0, NULL, MODEL_WRONG, {0}},
    {"\"BG95\"", 0, NULL, MODEL_WRONG, {0}},
    {"5", 0, NULL, MODEL_WRONG, {0}},
    {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick amounts[] = {
    {"1", 100, NULL, MODEL_GOOD, {0}},          {"0.01", 1, NULL, MODEL_GOOD, {0}},
    {"125.50", 12550, NULL, MODEL_GOOD, {0}},   {"100000", 10000000, NULL, MODEL_GOOD, {0}},
    {"0", 0, NULL, MODEL_WRONG, {0}},           {"-1", 0, NULL, MODEL_WRONG, {0}},
    {"100000.01", 0, NULL, MODEL_WRONG, {0}},   {"0.001", 0, NULL, MODEL_WRONG, {0}},
    {"\"1\"", 0, NULL, MODEL_WRONG, {0}},       {"true", 0, NULL, MODEL_WRONG, {0}},
    {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const char reason_most[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                  "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char reason_most_json[] = "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                       "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"";
static const char reason_past_json[] = "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                       "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"";

static const model_pick reasons[] = {
    {"\"r\"", 0, "r", MODEL_GOOD, {0}},
    {"\"Ice for the bar\"", 0, "Ice for the bar", MODEL_GOOD, {0}},
    {reason_most_json, 0, reason_most, MODEL_GOOD, {0}},
    {"\"\"", 0, NULL, MODEL_WRONG, {0}},
    {reason_past_json, 0, NULL, MODEL_WRONG, {0}},
    {"\"a\\nb\"", 0, NULL, MODEL_WRONG, {0}},
    {"5", 0, NULL, MODEL_WRONG, {0}},
    {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick statuses[] = {
    {"\"open\"", BANK_LIST_OPEN, NULL, MODEL_GOOD, {0}},     {"\"paid\"", BANK_LIST_PAID, NULL, MODEL_GOOD, {0}},
    {"\"cancelled\"", BANK_LIST_CANCELLED, NULL, MODEL_GOOD, {0}}, {"\"all\"", BANK_LIST_ALL, NULL, MODEL_GOOD, {0}},
    {"\"Open\"", 0, NULL, MODEL_WRONG, {0}},                 {"1", 0, NULL, MODEL_WRONG, {0}},
    {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const model_pick requests[] = {
    {"1", 1, NULL, MODEL_GOOD, {0}},       {"2", 2, NULL, MODEL_GOOD, {0}},       {"3", 3, NULL, MODEL_GOOD, {0}},
    {"4", 4, NULL, MODEL_GOOD, {0}},       {"2047", 2047, NULL, MODEL_GOOD, {0}}, {"2048", 2048, NULL, MODEL_GOOD, {0}},
    {"0", 0, NULL, MODEL_WRONG, {0}},      {"2049", 0, NULL, MODEL_WRONG, {0}},   {"-1", 0, NULL, MODEL_WRONG, {0}},
    {"\"1\"", 0, NULL, MODEL_WRONG, {0}},  {"1.5", 0, NULL, MODEL_WRONG, {0}},   {"null", 0, NULL, MODEL_WRONG, {0}},
};

static const char *const wrong_ids[] = {"[]", "\"3\"", "null", "[1,\"2\"]", "[1.5]", "[-1]"};

static const uint32_t id_extremes[] = {8192, 8193, 999999999, 1000000000, 0};

static const model_pick absent = {NULL, 0, NULL, MODEL_ABSENT, {0}};

static const model_pick *pick(const model_pick *picks, size_t count, uint8_t selector) {
    size_t index = selector % (count + 1u);
    return index == count ? &absent : &picks[index];
}

static const model_pick *seldom(const model_pick *picks, size_t count, uint8_t selector) {
    if (selector % 4u != 0u) return selector % 8u == 1u ? &picks[0] : &absent;
    return pick(picks, count, (uint8_t)(selector >> 2));
}

static const model_pick *mostly(const model_pick *picks, size_t count, size_t usual, uint8_t selector) {
    if (selector % 8u != 0u) return &picks[(selector >> 3) % usual];
    return &picks[(selector >> 3) % count];
}

void bank_ask_model_day_text(int64_t day, char *text, size_t capacity) {
    int64_t shifted = day + 719468;
    int64_t era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    int64_t of_era = shifted - era * 146097;
    int64_t year_of_era = (of_era - of_era / 1460 + of_era / 36524 - of_era / 146096) / 365;
    int64_t of_year = of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_from_march = (5 * of_year + 2) / 153;
    int64_t month = month_from_march < 10 ? month_from_march + 3 : month_from_march - 9;
    int64_t year = year_of_era + era * 400 + (month <= 2 ? 1 : 0);
    snprintf(text, capacity, "%04lld-%02lld-%02lld", (long long)year, (long long)month,
             (long long)(of_year - (153 * month_from_march + 2) / 5 + 1));
}

static void date_of(model_call *call, uint8_t slot, uint8_t selector, int64_t base) {
    model_pick *date = &call->dates[slot];
    char shown[MODEL_DAY_JSON];
    uint8_t kind = selector % 8u;
    memset(date, 0, sizeof *date);
    if (kind < 3u) return;
    if (kind == 7u) {
        *date = fixed_days[(selector >> 3) % (sizeof fixed_days / sizeof fixed_days[0])];
        return;
    }
    date->number = base + day_steps[(selector >> 3) % (sizeof day_steps / sizeof day_steps[0])];
    bank_ask_model_day_text(date->number, shown, sizeof shown);
    snprintf(call->date_json[slot], MODEL_DAY_JSON, "\"%.10s\"", shown);
    date->json = call->date_json[slot];
    date->shape = date->number >= BANK_DAY_MIN && date->number <= BANK_DAY_MAX ? MODEL_GOOD : MODEL_WRONG;
}

static uint32_t next_id(uint32_t *seed) {
    *seed = *seed * 1103515245u + 12345u;
    if ((*seed >> 16) % 16u == 0u) return id_extremes[(*seed >> 20) % (sizeof id_extremes / sizeof id_extremes[0])];
    return 1u + (*seed >> 16) % 18u;
}

static bool ids_hold(const model_ids *ids) {
    if (ids->count < 1u || ids->count > BANK_INVOICES_MAX) return false;
    for (uint8_t index = 0; index < ids->count; index++) {
        if (ids->ids[index] < 1u || ids->ids[index] > 999999999u) return false;
        for (uint8_t before = 0; before < index; before++) {
            if (ids->ids[before] == ids->ids[index]) return false;
        }
    }
    return true;
}

static void ids_listed(model_ids *ids, uint8_t count, uint32_t seed) {
    size_t used = 1;
    ids->json[0] = '[';
    ids->count = count;
    for (uint8_t index = 0; index < count; index++) {
        ids->ids[index] = next_id(&seed);
        used += (size_t)snprintf(ids->json + used, sizeof ids->json - used, "%s%u", index == 0u ? "" : ",",
                                 ids->ids[index]);
    }
    snprintf(ids->json + used, sizeof ids->json - used, "]");
    ids->shape = ids_hold(ids) ? MODEL_GOOD : MODEL_WRONG;
}

static void ids_of(model_ids *ids, uint8_t selector, uint8_t spread) {
    uint8_t kind = selector % 8u;
    memset(ids, 0, sizeof *ids);
    if (kind < 3u) return;
    if (kind == 3u) {
        snprintf(ids->json, sizeof ids->json, "%s", wrong_ids[(selector >> 3) % (sizeof wrong_ids / sizeof wrong_ids[0])]);
        ids->shape = MODEL_WRONG;
        return;
    }
    ids_listed(ids, (uint8_t)(spread % 8u == 0u ? 1u + spread % MODEL_IDS_MOST : 1u + spread % 4u),
               (uint32_t)selector * 2654435761u + spread);
}

static void clear(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    memset(call, 0, sizeof *call);
    call->tool = tool;
    call->unknown_first = (selectors[0] & 0x80u) != 0u;
    if (selectors[0] % 32u < 5u) call->unknown = &unknown_keys[selectors[0] % 32u];
    call->offset = &absent;
    call->archived = &absent;
    call->payee = &absent;
    call->iban = &absent;
    call->amount = &absent;
    call->reason = &absent;
    call->status = &absent;
    call->request = &absent;
}

static void choose_card(model_call *call, const model_world *world, const uint8_t selectors[MODEL_SELECTORS]) {
    const model_pick *from = &call->dates[MODEL_FROM];
    date_of(call, MODEL_DATE, selectors[1] % 4u == 0u ? selectors[2] : 0u, world->tonight);
    date_of(call, MODEL_FROM, selectors[3], world->tonight);
    date_of(call, MODEL_UNTIL, selectors[4], (selectors[5] & 1u) != 0u && from->shape == MODEL_GOOD ? from->number
                                                                                                   : world->tonight);
    call->offset = seldom(card_offsets, sizeof card_offsets / sizeof card_offsets[0], selectors[6]);
}

static void choose_wallet(model_call *call, const model_world *world, const uint8_t selectors[MODEL_SELECTORS]) {
    call->archived = seldom(archived_picks, sizeof archived_picks / sizeof archived_picks[0], selectors[1]);
    date_of(call, MODEL_WALLET_FROM, selectors[3], world->today);
    date_of(call, MODEL_WALLET_UNTIL, selectors[4], world->today);
}

static void choose_request(model_call *call, const model_world *world, const uint8_t selectors[MODEL_SELECTORS]) {
    uint8_t whom = selectors[1] % 16u;
    if (whom < 8u || whom == 14u) call->payee = mostly(payees, sizeof payees / sizeof payees[0], 2, selectors[2]);
    if (whom >= 8u && whom <= 14u) call->iban = mostly(ibans, sizeof ibans / sizeof ibans[0], 3, selectors[7]);
    call->amount = pick(amounts, sizeof amounts / sizeof amounts[0], selectors[8] % 32u == 0u ? selectors[9] : 0u);
    call->reason = pick(reasons, sizeof reasons / sizeof reasons[0], selectors[10] % 32u == 0u ? selectors[11] : 0u);
    date_of(call, MODEL_DUE, selectors[12] % 16u == 0u ? selectors[13] : 3u, world->today);
    ids_of(&call->invoices, selectors[14], selectors[15]);
}

static void choose_closing(model_call *call, const model_world *world, const uint8_t selectors[MODEL_SELECTORS]) {
    call->request = selectors[1] % 16u == 1u ? &absent : mostly(requests, sizeof requests / sizeof requests[0], 4, selectors[2]);
    if (call->tool == MODEL_LIST) {
        call->status = seldom(statuses, sizeof statuses / sizeof statuses[0], selectors[3]);
        call->offset = seldom(list_offsets, sizeof list_offsets / sizeof list_offsets[0], selectors[6]);
        if (selectors[1] % 2u == 1u) call->request = &absent;
        return;
    }
    if (call->tool == MODEL_MARK) date_of(call, MODEL_PAID, selectors[4], world->today);
}

void bank_ask_model_choose(model_call *call, const model_world *world, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    clear(call, tool, selectors);
    if (tool == MODEL_CARD) choose_card(call, world, selectors);
    else if (tool == MODEL_WALLET) choose_wallet(call, world, selectors);
    else if (tool == MODEL_REQUEST) choose_request(call, world, selectors);
    else choose_closing(call, world, selectors);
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

static void date_members(model_writer *writer, const model_call *call) {
    member(writer, "\"date\"", &call->dates[MODEL_DATE]);
    member(writer, "\"to_date\"", &call->dates[MODEL_UNTIL]);
    member(writer, "\"from_date\"", &call->dates[MODEL_FROM]);
    member(writer, "\"from_date\"", &call->dates[MODEL_WALLET_FROM]);
    member(writer, "\"to_date\"", &call->dates[MODEL_WALLET_UNTIL]);
    member(writer, "\"due_date\"", &call->dates[MODEL_DUE]);
    member(writer, "\"paid_date\"", &call->dates[MODEL_PAID]);
}

uint32_t bank_ask_model_json(const model_call *call, char *json, size_t capacity) {
    model_writer writer = {json, capacity, 0, true};
    put(&writer, "{");
    unknown_member(&writer, call, true);
    member(&writer, "\"offset\"", call->offset);
    member(&writer, "\"include_archived\"", call->archived);
    member(&writer, "\"reason\"", call->reason);
    date_members(&writer, call);
    member(&writer, "\"iban\"", call->iban);
    member(&writer, "\"amount\"", call->amount);
    member(&writer, "\"beneficiary_id\"", call->payee);
    member(&writer, "\"status\"", call->status);
    member(&writer, "\"request_id\"", call->request);
    if (call->invoices.shape != MODEL_ABSENT) member_text(&writer, "\"invoice_ids\"", call->invoices.json);
    unknown_member(&writer, call, false);
    put(&writer, "}");
    return (uint32_t)writer.used;
}
