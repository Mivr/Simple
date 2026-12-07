#include "systems/money/books/ask_lines/tests/ask_lines_model.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"


static const model_pick month_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-05\"", NULL, "2026-05-01", 0},
    {"\"2026-13\"", "month: give a month as YYYY-MM.", NULL, 0}, {"\"2099-12\"", NULL, "2099-12-01", 0}};
static const model_pick from_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-10-01\"", NULL, "2026-10-01", 0}, {"\"2026-11-20\"", NULL, "2026-11-20", 0},
    {"\"x\"", "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};
static const model_pick to_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-11-15\"", NULL, "2026-11-15", 0}, {"\"2026-12-05\"", NULL, "2026-12-05", 0},
    {"\"2026-12-02\"", NULL, "2026-12-02", 0},
    {"7", "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};
static const model_pick held_picks[] = {{NULL, NULL, NULL, 0}, {"\"pay-old\"", NULL, NULL, 1}, {"\"2\"", NULL, NULL, 2},
                                        {"\"nope\"", "account: give an account label or id from accounts.", NULL, 0}};
static const model_pick source_picks[] = {{NULL, NULL, NULL, 1}, {"\"bank\"", NULL, NULL, 1}, {"\"cash\"", NULL, NULL, 2},
                                          {"\"till\"", "source: give bank or cash.", NULL, 0}};
static const model_pick status_picks[] = {{NULL, NULL, NULL, 1}, {"\"unmatched\"", NULL, NULL, 1},
                                          {"\"matched\"", NULL, NULL, 2}, {"\"all\"", NULL, NULL, 3},
                                          {"\"open\"", "status: give unmatched, matched or all.", NULL, 0}};
static const model_pick offset_picks[] = {{NULL, NULL, NULL, 0}, {"0", NULL, NULL, 0}, {"16384", NULL, NULL, 16384},
                                          {"16385", "offset: give a whole number from 0 to 16384.", NULL, 0}};

static const model_pick label_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"new-one\"", NULL, "new-one", 0}, {"\"pay-old\"", NULL, "pay-old", 0},
    {"\"wallet-eur\"", NULL, "wallet-eur", 0},
    {"\"Bad\"", "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.", NULL, 0}};
static const model_pick kind_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"bank\"", NULL, NULL, 1}, {"\"payment_institution\"", NULL, NULL, 2},
    {"\"x\"", "kind: give bank, payment_institution, acquirer_wallet or other.", NULL, 0}};
static const model_pick currency_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"EUR\"", NULL, NULL, 978}, {"\"BGN\"", NULL, NULL, 975},
    {"\"eur\"", "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.", NULL, 0}};
static const model_pick iban_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"LT12 3500 0100 0123 4567\"", NULL, "LT123500010001234567", 0},
    {"\"BG18XMPL91550123456789\"", NULL, "BG18XMPL91550123456789", 0},
    {"\"BG-1\"", "iban: give 15 to 34 letters and digits; spaces are removed.", NULL, 0}};
static const model_pick opened_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2024-01-15\"", NULL, "2024-01-15", 0},
    {"\"2026-02-30\"", "opened_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};
static const model_pick closed_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-06-30\"", NULL, "2026-06-30", 0}, {"\"\"", NULL, "", 0},
    {"\"soon\"", "closed_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};

static const model_pick owner_picks[] = {
    {NULL, "account: required.", NULL, 0}, {"\"pay-old\"", NULL, NULL, 1}, {"\"wallet-eur\"", NULL, NULL, 2},
    {"\"zzz\"", "account: give an account label or id from accounts.", NULL, 0}};
static const model_pick statement_picks[] = {{NULL, NULL, NULL, 0}, {"1", NULL, NULL, 1},
                                             {"0", "statement_id: give a whole number from 1 to 1024.", NULL, 0},
                                             {"99", "statement_id: no statement 99.", NULL, 0}};
static const model_pick first_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-11-01\"", NULL, "2026-11-01", 0},
    {"\"2026-11-31\"", "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};
static const model_pick last_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-11-30\"", NULL, "2026-11-30", 0}, {"\"2026-10-31\"", NULL, "2026-10-31", 0},
    {"\"2027-12-31\"", NULL, "2027-12-31", 0}, {"\"2027-12-06\"", NULL, "2027-12-06", 0},
    {"\"2100-01-01\"", "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};
static const model_pick opening_picks[] = {
    {NULL, NULL, NULL, 0}, {"0", NULL, NULL, 0}, {"-3.5", NULL, NULL, -350},
    {"1.234", "opening: give an amount with at most two decimals, at most 100000000 in size.", NULL, 0}};
static const model_pick closing_picks[] = {
    {NULL, NULL, NULL, 0}, {"12.5", NULL, NULL, 1250}, {"100000000", NULL, NULL, 10000000000},
    {"1e3", "closing: give an amount with at most two decimals, at most 100000000 in size.", NULL, 0}};
static const model_pick count_picks[] = {{NULL, NULL, NULL, 0}, {"40", NULL, NULL, 40}, {"0", NULL, NULL, 0},
                                         {"8193", "line_count: give a whole number from 0 to 8192.", NULL, 0}};
static const model_pick md5_picks[] = {{NULL, NULL, NULL, 0},
                                       {"\"00112233445566778899AABBCCDDEEFF\"", NULL, "00112233445566778899AABBCCDDEEFF", 0},
                                       {"\"9b2f6c1d0e4a4b7c8d9e0f1a2b3c4d5g\"", "md5: give 32 hex digits.", NULL, 0}};
static const model_pick file_picks[] = {{NULL, NULL, NULL, 0}, {"2", NULL, NULL, 2}, {"9", "file_id: no file 9.", NULL, 0},
                                        {"0", "file_id: give a whole number from 1 to 8192.", NULL, 0}};
static const model_pick entered_picks[] = {{NULL, NULL, NULL, 0}, {"\"file\"", NULL, NULL, 1}, {"\"typed\"", NULL, NULL, 2},
                                           {"\"pdf\"", "entered: give file or typed.", NULL, 0}};
static const model_pick source_file_picks[] = {{NULL, NULL, NULL, 0}, {"2", NULL, NULL, 2}, {"3", NULL, NULL, 3},
                                               {"6", "source_file_id: no file 6.", NULL, 0}};

static const model_pick batch_owner_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"pay-old\"", NULL, NULL, 1}, {"\"wallet-eur\"", NULL, NULL, 2},
    {"\"none\"", "account: give an account label or id from accounts.", NULL, 0}};
static const model_pick batch_statement_picks[] = {
    {NULL, "statement_id: required.", NULL, 0}, {"1", NULL, NULL, 1}, {"7", "statement_id: no statement 7.", NULL, 0},
    {"\"1\"", "statement_id: give a whole number from 1 to 1024.", NULL, 0}};
static const model_pick lines_picks[] = {
    {NULL, "lines: required.", NULL, 0}, {"[]", "lines: give 1 to 50 lines.", NULL, 0}, {"", NULL, NULL, MODEL_ARRAY}};

static const model_slot accounts_slots[] = {
    {"month", month_picks, sizeof month_picks / sizeof month_picks[0], 0, {0}},
};
static const model_slot range_slots[] = {
    {"month", month_picks, sizeof month_picks / sizeof month_picks[0], 0, {0}},
    {"from_date", from_picks, sizeof from_picks / sizeof from_picks[0], 0, {0}},
    {"to_date", to_picks, sizeof to_picks / sizeof to_picks[0], 0, {0}},
    {"account", held_picks, sizeof held_picks / sizeof held_picks[0], 0, {0}},
    {"source", source_picks, sizeof source_picks / sizeof source_picks[0], 0, {0}},
    {"status", status_picks, sizeof status_picks / sizeof status_picks[0], 0, {0}},
    {"offset", offset_picks, sizeof offset_picks / sizeof offset_picks[0], 0, {0}},
};
static const model_slot account_slots[] = {
    {"account", held_picks, sizeof held_picks / sizeof held_picks[0], 1, {0}},
    {"label", label_picks, sizeof label_picks / sizeof label_picks[0], 1, {0}},
    {"kind", kind_picks, sizeof kind_picks / sizeof kind_picks[0], 0, {0}},
    {"currency", currency_picks, sizeof currency_picks / sizeof currency_picks[0], 0, {0}},
    {"iban", iban_picks, sizeof iban_picks / sizeof iban_picks[0], 0, {0}},
    {"opened_date", opened_picks, sizeof opened_picks / sizeof opened_picks[0], 0, {0}},
    {"closed_date", closed_picks, sizeof closed_picks / sizeof closed_picks[0], 0, {0}},
};
static const model_slot statement_slots[] = {
    {"account", owner_picks, sizeof owner_picks / sizeof owner_picks[0], 1, {0}},
    {"statement_id", statement_picks, sizeof statement_picks / sizeof statement_picks[0], 0, {0}},
    {"from_date", first_picks, sizeof first_picks / sizeof first_picks[0], 1, {0}},
    {"to_date", last_picks, sizeof last_picks / sizeof last_picks[0], 1, {0}},
    {"opening", opening_picks, sizeof opening_picks / sizeof opening_picks[0], 1, {0}},
    {"closing", closing_picks, sizeof closing_picks / sizeof closing_picks[0], 1, {0}},
    {"line_count", count_picks, sizeof count_picks / sizeof count_picks[0], 1, {0}},
    {"md5", md5_picks, sizeof md5_picks / sizeof md5_picks[0], 0, {0}},
    {"file_id", file_picks, sizeof file_picks / sizeof file_picks[0], 0, {0}},
    {"entered", entered_picks, sizeof entered_picks / sizeof entered_picks[0], 0, {0}},
    {"source_file_id", source_file_picks, sizeof source_file_picks / sizeof source_file_picks[0], 0, {0}},
};
static const model_slot batch_slots[] = {
    {"account", batch_owner_picks, sizeof batch_owner_picks / sizeof batch_owner_picks[0], 0, {0}},
    {"statement_id", batch_statement_picks, sizeof batch_statement_picks / sizeof batch_statement_picks[0], 1, {0}},
    {"lines", lines_picks, sizeof lines_picks / sizeof lines_picks[0], 2, {0}},
};

const model_tool ask_lines_model_tools[MODEL_TOOLS] = {
    {accounts_slots, 1, {0}}, {account_slots, 7, {0}}, {statement_slots, 11, {0}}, {batch_slots, 3, {0}},
    {range_slots, 7, {0}}};

static const model_pick booked_picks[] = {
    {NULL, "booked_date: required.", NULL, 0}, {"\"2026-11-03\"", NULL, "2026-11-03", 0},
    {"\"03.11.2026\"", "booked_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0},
    {"\"2026-11-20\"", NULL, "2026-11-20", 0}};
static const model_pick amount_picks[] = {
    {NULL, "amount: required.", NULL, 0}, {"1.5", NULL, NULL, 150}, {"-0.3", NULL, NULL, -30},
    {"0", "amount: give an amount with at most two decimals, not 0, at most 1000000 in size.", NULL, 0},
    {"1000000", NULL, NULL, 100000000}};
static const model_pick ref_picks[] = {
    {NULL, "bank_ref: required.", NULL, 0}, {"\"0C5E7A101D2B4C3D9E4F5A6B7C8D9E0F\"", NULL, "0C5E7A101D2B4C3D9E4F5A6B7C8D9E0F", 0},
    {"\"00112233445566778899aabbccddeeff\"", NULL, "00112233445566778899aabbccddeeff", 0},
    {"\"\"", "bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.", NULL, 0}};
static const model_pick seq_picks[] = {{NULL, "seq: required.", NULL, 0}, {"1", NULL, NULL, 1}, {"65535", NULL, NULL, 65535},
                                       {"0", "seq: give a whole number from 1 to 65535.", NULL, 0}};
static const model_pick value_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-11-03\"", NULL, "2026-11-03", 0}, {"\"2026-11-05\"", NULL, "2026-11-05", 0},
    {"\"2026-11-11\"", NULL, "2026-11-11", 0},
    {"\"x\"", "value_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};
static const model_pick balance_picks[] = {
    {NULL, NULL, NULL, INT64_MIN}, {"4", NULL, NULL, 400}, {"-100000000", NULL, NULL, -10000000000},
    {"1.001", "balance_after: give an amount with at most two decimals, at most 100000000 in size.", NULL, 0}};
static const model_pick line_kind_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"fee\"", NULL, NULL, 2},
    {"\"card\"", "kind: give one of unknown, card_settlement, fee, transfer_in, transfer_out, own_transfer, payout, "
                 "cash_deposit, cash_withdrawal, card_payment, tax, salary, interest, refund or other.", NULL, 0}};
static const model_pick rows_picks[] = {{NULL, NULL, NULL, 1}, {"3", NULL, NULL, 3},
                                        {"0", "rows: give a whole number from 1 to 65535.", NULL, 0}};
static const model_pick night_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"2026-11-02\"", NULL, "2026-11-02", 0}, {"\"2026-10-26\"", NULL, "2026-10-26", 0},
    {"\"2026-11\"", "night: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", NULL, 0}};
static const model_pick name_picks[] = {{NULL, NULL, NULL, 0}, {"\"ab\"", NULL, "ab", 0},
                                        {"\"a\\nb\"", "name: give text without control characters.", NULL, 0}};
static const model_pick reference_picks[] = {{NULL, NULL, NULL, 0}, {"\"Rent\"", NULL, "Rent", 0},
                                             {"7", "reference: give text without control characters.", NULL, 0}};
static const model_pick party_picks[] = {
    {NULL, NULL, NULL, 0}, {"\"bg80 bnbg 9661 1020 3456 78\"", NULL, "BG80BNBG96611020345678", 0},
    {"\"BG-12\"", "party_account: give 1 to 34 letters and digits; spaces are removed.", NULL, 0}};

const model_slot model_line_slots[MODEL_SLOTS] = {
    {"booked_date", booked_picks, sizeof booked_picks / sizeof booked_picks[0], 1, {0}},
    {"amount", amount_picks, sizeof amount_picks / sizeof amount_picks[0], 1, {0}},
    {"bank_ref", ref_picks, sizeof ref_picks / sizeof ref_picks[0], 1, {0}},
    {"seq", seq_picks, sizeof seq_picks / sizeof seq_picks[0], 1, {0}},
    {"value_date", value_picks, sizeof value_picks / sizeof value_picks[0], 0, {0}},
    {"balance_after", balance_picks, sizeof balance_picks / sizeof balance_picks[0], 0, {0}},
    {"kind", line_kind_picks, sizeof line_kind_picks / sizeof line_kind_picks[0], 0, {0}},
    {"rows", rows_picks, sizeof rows_picks / sizeof rows_picks[0], 0, {0}},
    {"night", night_picks, sizeof night_picks / sizeof night_picks[0], 0, {0}},
    {"name", name_picks, sizeof name_picks / sizeof name_picks[0], 0, {0}},
    {"reference", reference_picks, sizeof reference_picks / sizeof reference_picks[0], 0, {0}},
    {"party_account", party_picks, sizeof party_picks / sizeof party_picks[0], 0, {0}},
};

enum { MODEL_TOP_USUAL = 0xC0, MODEL_LINE_USUAL = 0xE0 };

int32_t model_day(const char *text) {
    int32_t day = 0;
    if (text == NULL || !eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

static const model_pick *model_pick_of(const model_slot *slot, uint8_t selector, uint8_t usual_bits) {
    if ((selector & usual_bits) != 0u) return &slot->picks[slot->usual];
    return &slot->picks[selector % slot->count];
}

void ask_lines_model_choose(model_call *call, uint8_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    const model_tool *shape = &ask_lines_model_tools[tool % MODEL_TOOLS];
    memset(call, 0, sizeof *call);
    call->tool = (uint16_t)(tool % MODEL_TOOLS);
    call->unknown = (selectors[0] & 7u) == 0u;
    call->line_count = (uint8_t)(1u + (selectors[0] >> 3) % MODEL_LINES);
    for (uint8_t slot = 0; slot < shape->count; slot++) {
        call->top[slot] = model_pick_of(&shape->slots[slot], selectors[1 + slot], MODEL_TOP_USUAL);
    }
    for (uint8_t line = 0; line < MODEL_LINES; line++) {
        for (uint8_t slot = 0; slot < MODEL_SLOTS; slot++) {
            uint8_t selector = selectors[1 + MODEL_SLOTS * (line + 1) + slot];
            call->line[line][slot] = model_pick_of(&model_line_slots[slot], selector, MODEL_LINE_USUAL);
        }
    }
}

bool ask_lines_model_given(const model_pick *pick) {
    return pick->json != NULL && pick->wrong == NULL;
}

void ask_lines_model_fail(model_run *run, const char *text) {
    if (run->failed) return;
    run->failed = true;
    (void)snprintf(run->text, sizeof run->text, "%s%s", run->naming, text);
}

bool model_walk(model_run *run, const model_pick *const *picks, uint8_t from, uint8_t upto) {
    for (uint8_t slot = from; slot < upto; slot++) {
        if (picks[slot]->wrong != NULL) ask_lines_model_fail(run, picks[slot]->wrong);
    }
    return !run->failed;
}

void ask_lines_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    want->kind = kind;
    want->bytes = fixed_bytes;
    memcpy(want->payload, fixed, fixed_bytes);
}

void ask_lines_model_append(model_expect *want, const void *bytes, size_t length) {
    if (length == 0u || want->bytes + length > sizeof want->payload) return;
    memcpy(want->payload + want->bytes, bytes, length);
    want->bytes += (uint32_t)length;
}

void ask_lines_model_answer(const model_run *run, model_expect *want, const books_answered *answered) {
    books_answered fixed = *answered;
    size_t length = answered->outcome == BOOKS_OUTCOME_READ ? 0u : strlen(run->text);
    fixed.call = *run->prefix;
    fixed.text_bytes = (uint16_t)length;
    ask_lines_model_put(want, BOOKS_ANSWERED_LINES, &fixed, sizeof fixed);
    ask_lines_model_append(want, run->text, length);
}

void model_refused(const model_run *run, model_expect *want) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_BAD_ARGUMENTS};
    ask_lines_model_answer(run, want, &answered);
}

void ask_lines_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want) {
    static void (*const tools[MODEL_TOOLS])(model_run *, model_expect *) = {
        ask_lines_model_accounts, ask_lines_model_set_account, ask_lines_model_statement, model_lines_batch, ask_lines_model_range};
    model_run run = {.call = call, .prefix = prefix, .naming = ""};
    memset(want, 0, sizeof *want);
    if (call->unknown) ask_lines_model_fail(&run, "unknown argument: zzz.");
    tools[call->tool](&run, want);
}

static void model_write(char *json, size_t capacity, size_t *used, const char *text) {
    size_t length = strlen(text);
    if (*used + length + 1u > capacity) return;
    memcpy(json + *used, text, length + 1u);
    *used += length;
}

static void model_pair(const char *name, const char *value, char *json, size_t *used) {
    model_write(json, MODEL_JSON_CAP, used, *used > 1u && json[*used - 1u] != '{' ? ",\"" : "\"");
    model_write(json, MODEL_JSON_CAP, used, name);
    model_write(json, MODEL_JSON_CAP, used, "\":");
    model_write(json, MODEL_JSON_CAP, used, value);
}

static void model_object(const model_slot *slots, const model_pick *const *picks, char *json, size_t *used) {
    for (uint8_t slot = 0; slot < MODEL_SLOTS && slots[slot].name != NULL; slot++) {
        if (picks[slot] != NULL && picks[slot]->json != NULL && picks[slot]->json[0] != 0) {
            model_pair(slots[slot].name, picks[slot]->json, json, used);
        }
    }
}

static void model_array(const model_call *call, char *json, size_t *used) {
    model_pair("lines", "[", json, used);
    for (uint8_t line = 0; line < call->line_count; line++) {
        model_write(json, MODEL_JSON_CAP, used, line == 0u ? "{" : ",{");
        model_object(model_line_slots, call->line[line], json, used);
        model_write(json, MODEL_JSON_CAP, used, "}");
    }
    model_write(json, MODEL_JSON_CAP, used, "]");
}

uint32_t ask_lines_model_json(const model_call *call, char *json, size_t capacity) {
    static model_slot slots[MODEL_SLOTS + 1];
    const model_tool *shape = &ask_lines_model_tools[call->tool];
    size_t used = 0;
    if (capacity < MODEL_JSON_CAP) return 0;
    memset(slots, 0, sizeof slots);
    memcpy(slots, shape->slots, shape->count * sizeof slots[0]);
    model_write(json, capacity, &used, "{");
    model_object(slots, call->top, json, &used);
    if (call->tool == MODEL_TOOL_BATCH && call->top[MODEL_LINES_SLOT]->number == MODEL_ARRAY) {
        model_array(call, json, &used);
    }
    if (call->unknown) model_pair("zzz", "1", json, &used);
    model_write(json, capacity, &used, "}");
    return (uint32_t)used;
}
