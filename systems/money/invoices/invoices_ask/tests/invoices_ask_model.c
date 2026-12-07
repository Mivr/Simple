#include "systems/money/invoices/invoices_ask/tests/invoices_ask_model.h"

#include <string.h>

static const char date_wrong[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
static const char amount_wrong[] = ": give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.";
static const char offset_wrong[] = ": give a whole number from 0 to 8192.";
static const char note_wrong[] = ": give 1 to 160 bytes of text without line breaks.";

static const model_pick invoice_picks[] = {
    {"1", NULL, 1, MODEL_GOOD, {0}},        {"2", NULL, 2, MODEL_GOOD, {0}},
    {"3", NULL, 3, MODEL_GOOD, {0}},        {"8192", NULL, 8192, MODEL_GOOD, {0}},
    {"300", NULL, 300, MODEL_GOOD, {0}},    {"0", ": give a whole number from 1 to 8192.", 0, MODEL_WRONG, {0}},
    {"8193", ": give a whole number from 1 to 8192.", 0, MODEL_WRONG, {0}},
    {"\"1\"", ": give a whole number from 1 to 8192.", 0, MODEL_WRONG, {0}},
    {"1.5", ": give a whole number from 1 to 8192.", 0, MODEL_WRONG, {0}},
};
static const model_pick drive_picks[] = {
    {"\"D1\"", "D1", 0, MODEL_GOOD, {0}},
    {"\"A-_9\"", "A-_9", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give the Drive file id: 1 to 64 letters, digits, - or _.", 0, MODEL_WRONG, {0}},
    {"\"a b\"", ": give the Drive file id: 1 to 64 letters, digits, - or _.", 0, MODEL_WRONG, {0}},
};
static const model_pick path_picks[] = {
    {"\"inbox/a.pdf\"", "inbox/a.pdf", 0, MODEL_GOOD, {0}},
    {"\"\xD1\x84\xD0\xB0.pdf\"", "\xD1\x84\xD0\xB0.pdf", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 1 to 255 bytes of text without line breaks.", 0, MODEL_WRONG, {0}},
    {"\"a\\nb\"", ": give 1 to 255 bytes of text without line breaks.", 0, MODEL_WRONG, {0}},
};
static const model_pick md5_picks[] = {
    {"\"00112233445566778899aabbccddeeff\"", "00112233445566778899aabbccddeeff", 0, MODEL_GOOD, {0}},
    {"\"0F1C293643505D6A7784919EABB8C5D2\"", "0F1C293643505D6A7784919EABB8C5D2", 0, MODEL_GOOD, {0}},
    {"\"0815222f3c495663707d8a97a4b1becb\"", "0815222f3c495663707d8a97a4b1becb", 0, MODEL_GOOD, {0}},
    {"\"0123\"", ": give the file's MD5 checksum as 32 hexadecimal digits.", 0, MODEL_WRONG, {0}},
    {"\"0123456789abcdef0123456789ABCDEG\"", ": give the file's MD5 checksum as 32 hexadecimal digits.", 0, MODEL_WRONG,
     {0}},
    {"7", ": give the file's MD5 checksum as 32 hexadecimal digits.", 0, MODEL_WRONG, {0}},
};
static const model_pick size_picks[] = {
    {"1", NULL, 1, MODEL_GOOD, {0}},
    {"4294967295", NULL, 4294967295, MODEL_GOOD, {0}},
    {"0", ": give a whole number from 1 to 4294967295.", 0, MODEL_WRONG, {0}},
    {"4294967296", ": give a whole number from 1 to 4294967295.", 0, MODEL_WRONG, {0}},
    {"\"5\"", ": give a whole number from 1 to 4294967295.", 0, MODEL_WRONG, {0}},
};
static const model_pick mime_picks[] = {
    {"\"application/pdf\"", NULL, 1, MODEL_GOOD, {0}},       {"\"IMAGE/png\"", NULL, 2, MODEL_GOOD, {0}},
    {"\"text/csv; charset=utf-8\"", NULL, 3, MODEL_GOOD, {0}}, {"\"text/plain\"", NULL, 4, MODEL_GOOD, {0}},
    {"\"\"", NULL, 5, MODEL_GOOD, {0}},                      {"\"text/html\"", NULL, 5, MODEL_GOOD, {0}},
    {"7", ": give the MIME type as text, at most 255 bytes.", 0, MODEL_WRONG, {0}},
};
static const model_pick modified_picks[] = {
    {"0", NULL, 0, MODEL_GOOD, {0}},
    {"4102444799", NULL, 4102444799, MODEL_GOOD, {0}},
    {"-1", ": give Unix seconds from 0 to 4102444799.", 0, MODEL_WRONG, {0}},
    {"4102444800", ": give Unix seconds from 0 to 4102444799.", 0, MODEL_WRONG, {0}},
};
static const model_pick include_picks[] = {
    {"true", NULL, 1, MODEL_GOOD, {0}},
    {"false", NULL, 0, MODEL_GOOD, {0}},
    {"\"yes\"", ": give true or false.", 0, MODEL_WRONG, {0}},
};
static const model_pick offset_picks[] = {
    {"0", NULL, 0, MODEL_GOOD, {0}},           {"7", NULL, 7, MODEL_GOOD, {0}},
    {"8192", NULL, 8192, MODEL_GOOD, {0}},     {"8193", offset_wrong, 0, MODEL_WRONG, {0}},
    {"-1", offset_wrong, 0, MODEL_WRONG, {0}}, {"1.5", offset_wrong, 0, MODEL_WRONG, {0}},
};
static const model_pick outcome_picks[] = {
    {"\"read\"", NULL, INVOICES_READ, MODEL_GOOD, {0}},
    {"\"unreadable\"", NULL, INVOICES_UNREADABLE, MODEL_GOOD, {0}},
    {"\"not_an_invoice\"", NULL, INVOICES_NOT_INVOICE, MODEL_GOOD, {0}},
    {"\"skipped\"", NULL, INVOICES_SKIPPED, MODEL_GOOD, {0}},
    {"\"new\"", ": give read, unreadable, not_an_invoice or skipped.", 0, MODEL_WRONG, {0}},
};
static const model_pick note_picks[] = {
    {"\"two pages\"", "two pages", 0, MODEL_GOOD, {0}},
    {"\"\xD1\x84 note\"", "\xD1\x84 note", 0, MODEL_GOOD, {0}},
    {"\"\"", note_wrong, 0, MODEL_WRONG, {0}},
    {"\"a\\tb\"", note_wrong, 0, MODEL_WRONG, {0}},
};
static const model_pick supplier_picks[] = {
    {"\"Example Trade Ltd\"", "Example Trade Ltd", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 1 to 120 bytes of text without line breaks.", 0, MODEL_CLEAR, {0}},
    {"\"a\\nb\"", ": give 1 to 120 bytes of text without line breaks.", 0, MODEL_WRONG, {0}},
};
static const model_pick eik_picks[] = {
    {"\"301 186 429\"", "301186429", 0, MODEL_GOOD, {0}},
    {"\"2041234551234\"", "2041234551234", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 9 or 13 digits.", 0, MODEL_CLEAR, {0}},
    {"\"12345\"", ": give 9 or 13 digits.", 0, MODEL_WRONG, {0}},
};
static const model_pick vat_picks[] = {
    {"\"bg301186429\"", "BG301186429", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 4 to 14 letters and digits starting with two letters, for example BG204123454.", 0, MODEL_CLEAR, {0}},
    {"\"B1234\"", ": give 4 to 14 letters and digits starting with two letters, for example BG204123454.", 0, MODEL_WRONG,
     {0}},
};
static const model_pick iban_picks[] = {
    {"\"bg42 zzbk 4002 1000 0005 55\"", "BG42ZZBK40021000000555", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.", 0,
     MODEL_CLEAR, {0}},
    {"\"BGXX\"", ": give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.", 0,
     MODEL_WRONG, {0}},
};
static const model_pick bic_picks[] = {
    {"\"zzbkbgsf\"", "ZZBKBGSF", 0, MODEL_GOOD, {0}},
    {"\"XMPLBGSFXXX\"", "XMPLBGSFXXX", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 8 or 11 letters and digits starting with four letters.", 0, MODEL_CLEAR, {0}},
    {"\"XMP1BGSF\"", ": give 8 or 11 letters and digits starting with four letters.", 0, MODEL_WRONG, {0}},
};
static const model_pick number_picks[] = {
    {"\"77\"", "77", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 1 to 32 bytes of text without line breaks.", 0, MODEL_CLEAR, {0}},
    {"\"012345678901234567890123456789012\"", ": give 1 to 32 bytes of text without line breaks.", 0, MODEL_WRONG, {0}},
};
static const model_pick day_picks[] = {
    {"\"2026-11-02\"", NULL, 20759, MODEL_GOOD, {0}}, {"\"2000-01-01\"", NULL, 10957, MODEL_GOOD, {0}},
    {"\"2099-12-31\"", NULL, 47481, MODEL_GOOD, {0}}, {"\"\"", date_wrong, 0, MODEL_CLEAR, {0}},
    {"\"1999-12-31\"", date_wrong, 0, MODEL_WRONG, {0}}, {"\"2026-02-30\"", date_wrong, 0, MODEL_WRONG, {0}},
};
static const model_pick amount_picks[] = {
    {"100", NULL, 10000, MODEL_GOOD, {0}},       {"-0.05", NULL, -5, MODEL_GOOD, {0}},
    {"1000000", NULL, 100000000, MODEL_GOOD, {0}}, {"-1000000", NULL, -100000000, MODEL_GOOD, {0}},
    {"0", NULL, 0, MODEL_GOOD, {0}},             {"1.234", amount_wrong, 0, MODEL_WRONG, {0}},
    {"\"1\"", amount_wrong, 0, MODEL_WRONG, {0}}, {"1000000.01", amount_wrong, 0, MODEL_WRONG, {0}},
};
static const model_pick currency_picks[] = {
    {"\"EUR\"", NULL, 978, MODEL_GOOD, {0}}, {"\"TRY\"", NULL, 949, MODEL_GOOD, {0}},
    {"\"BGN\"", NULL, 975, MODEL_GOOD, {0}},
    {"\"eur\"", ": give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.", 0, MODEL_WRONG, {0}},
    {"\"\"", ": give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.", 0, MODEL_WRONG, {0}},
};
static const model_pick method_picks[] = {
    {"\"bank_transfer\"", NULL, 1, MODEL_GOOD, {0}}, {"\"card\"", NULL, 2, MODEL_GOOD, {0}},
    {"\"cash\"", NULL, 3, MODEL_GOOD, {0}},          {"\"other\"", NULL, 4, MODEL_GOOD, {0}},
    {"\"wire\"", ": give bank_transfer, card, cash or other.", 0, MODEL_WRONG, {0}},
};
static const model_pick kind_picks[] = {
    {"\"invoice\"", NULL, 1, MODEL_GOOD, {0}},    {"\"credit_note\"", NULL, 2, MODEL_GOOD, {0}},
    {"\"debit_note\"", NULL, 3, MODEL_GOOD, {0}}, {"\"proforma\"", NULL, 4, MODEL_GOOD, {0}},
    {"\"bill\"", ": give invoice, credit_note, debit_note or proforma.", 0, MODEL_WRONG, {0}},
};
static const model_pick paid_picks[] = {
    {"true", NULL, 1, MODEL_GOOD, {0}},
    {"false", NULL, 0, MODEL_GOOD, {0}},
    {"1", ": give true or false.", 0, MODEL_WRONG, {0}},
};
static const model_pick confidence_picks[] = {
    {"{\"net\":90}", NULL, 10 | 90 << 8, MODEL_GOOD, {0}},
    {"{\"vat\":0,\"paid_on_document\":100}", NULL, 11 | 0 << 8 | 16 << 16 | 100 << 24, MODEL_GOOD, {0}},
    {"{}", NULL, 0, MODEL_GOOD, {0}},
    {"{\"net\":101}", ": give an object from reading field names to whole numbers from 0 to 100.", 0, MODEL_WRONG, {0}},
    {"{\"path\":1}", ": path is not a reading field.", 0, MODEL_WRONG, {0}},
    {"[]", ": give an object from reading field names to whole numbers from 0 to 100.", 0, MODEL_WRONG, {0}},
};
static const model_pick review_picks[] = {
    {"[\"gross\",\"net\"]", NULL, 0x0A00, MODEL_GOOD, {0}},
    {"[\"iban\"]", NULL, 0x0008, MODEL_GOOD, {0}},
    {"[]", NULL, 0, MODEL_GOOD, {0}},
    {"\"iban\"", ": give an array of reading field names.", 0, MODEL_WRONG, {0}},
    {"[\"ibans\"]", ": ibans is not a reading field.", 0, MODEL_WRONG, {0}},
};
static const model_pick extractor_picks[] = {
    {"\"local\"", NULL, 0, MODEL_GOOD, {0}},
    {"\"local_and_claude\"", NULL, INVOICES_FLAG_CLAUDE, MODEL_GOOD, {0}},
    {"\"claude\"", ": give local or local_and_claude.", 0, MODEL_WRONG, {0}},
};
static const model_pick status_picks[] = {
    {"\"unpaid\"", NULL, 1, MODEL_GOOD, {0}}, {"\"paid\"", NULL, 2, MODEL_GOOD, {0}},
    {"\"all\"", NULL, 3, MODEL_GOOD, {0}},    {"\"problems\"", NULL, 4, MODEL_GOOD, {0}},
    {"\"open\"", ": give unpaid, paid, all or problems.", 0, MODEL_WRONG, {0}},
};
static const model_pick filter_picks[] = {
    {"\" Example \"", " Example ", 0, MODEL_GOOD, {0}},
    {"\"204123454\"", "204123454", 0, MODEL_GOOD, {0}},
    {"\"\"", ": give 1 to 120 bytes: the EIK, or part of the name.", 0, MODEL_WRONG, {0}},
};
static const model_pick entry_picks[] = {
    {"1", NULL, 1, MODEL_GOOD, {0}},          {"4", NULL, 4, MODEL_GOOD, {0}},
    {"6144", NULL, 6144, MODEL_GOOD, {0}},    {"0", ": give a whole number from 1 to 6144.", 0, MODEL_WRONG, {0}},
    {"6145", ": give a whole number from 1 to 6144.", 0, MODEL_WRONG, {0}},
};

static const model_slot file_slots[] = {
    {"drive_file_id", "drive_file_id: required.", drive_picks, sizeof drive_picks / sizeof drive_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"path", "path: required.", path_picks, sizeof path_picks / sizeof path_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"md5", "md5: required.", md5_picks, sizeof md5_picks / sizeof md5_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"size_bytes", "size_bytes: required.", size_picks, sizeof size_picks / sizeof size_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"mime_type", "mime_type: required.", mime_picks, sizeof mime_picks / sizeof mime_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"modified_utc_s", NULL, modified_picks, sizeof modified_picks / sizeof modified_picks[0], MODEL_ROLE_PLAIN, {0}},
};
static const model_slot waiting_slots[] = {
    {"include_unreadable", NULL, include_picks, sizeof include_picks / sizeof include_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"offset", NULL, offset_picks, sizeof offset_picks / sizeof offset_picks[0], MODEL_ROLE_PLAIN, {0}},
};

static const model_slot value_slots[MODEL_VALUES] = {
    {"supplier_name", NULL, supplier_picks, sizeof supplier_picks / sizeof supplier_picks[0], MODEL_ROLE_VALUE, {0}},
    {"supplier_eik", NULL, eik_picks, sizeof eik_picks / sizeof eik_picks[0], MODEL_ROLE_VALUE, {0}},
    {"supplier_vat_number", NULL, vat_picks, sizeof vat_picks / sizeof vat_picks[0], MODEL_ROLE_VALUE, {0}},
    {"iban", NULL, iban_picks, sizeof iban_picks / sizeof iban_picks[0], MODEL_ROLE_VALUE, {0}},
    {"bic", NULL, bic_picks, sizeof bic_picks / sizeof bic_picks[0], MODEL_ROLE_VALUE, {0}},
    {"invoice_number", NULL, number_picks, sizeof number_picks / sizeof number_picks[0], MODEL_ROLE_VALUE, {0}},
    {"issue_date", NULL, day_picks, sizeof day_picks / sizeof day_picks[0], MODEL_ROLE_VALUE, {0}},
    {"tax_event_date", NULL, day_picks, sizeof day_picks / sizeof day_picks[0], MODEL_ROLE_VALUE, {0}},
    {"due_date", NULL, day_picks, sizeof day_picks / sizeof day_picks[0], MODEL_ROLE_VALUE, {0}},
    {"net", NULL, amount_picks, sizeof amount_picks / sizeof amount_picks[0], MODEL_ROLE_VALUE, {0}},
    {"vat", NULL, amount_picks, sizeof amount_picks / sizeof amount_picks[0], MODEL_ROLE_VALUE, {0}},
    {"gross", NULL, amount_picks, sizeof amount_picks / sizeof amount_picks[0], MODEL_ROLE_VALUE, {0}},
    {"currency", NULL, currency_picks, sizeof currency_picks / sizeof currency_picks[0], MODEL_ROLE_VALUE, {0}},
    {"payment_method", NULL, method_picks, sizeof method_picks / sizeof method_picks[0], MODEL_ROLE_VALUE, {0}},
    {"document_kind", NULL, kind_picks, sizeof kind_picks / sizeof kind_picks[0], MODEL_ROLE_VALUE, {0}},
    {"paid_on_document", NULL, paid_picks, sizeof paid_picks / sizeof paid_picks[0], MODEL_ROLE_VALUE, {0}},
};

static const model_slot reading_head[] = {
    {"invoice_id", "invoice_id: required.", invoice_picks, sizeof invoice_picks / sizeof invoice_picks[0], MODEL_ROLE_INVOICE, {0}},
    {"outcome", "outcome: required.", outcome_picks, sizeof outcome_picks / sizeof outcome_picks[0], MODEL_ROLE_OUTCOME, {0}},
    {"reason", NULL, note_picks, sizeof note_picks / sizeof note_picks[0], MODEL_ROLE_REASON, {0}},
};
static const model_slot reading_tail[] = {
    {"confidence", NULL, confidence_picks, sizeof confidence_picks / sizeof confidence_picks[0], MODEL_ROLE_READ_ONLY, {0}},
    {"needs_review", NULL, review_picks, sizeof review_picks / sizeof review_picks[0], MODEL_ROLE_READ_ONLY, {0}},
    {"extractors", NULL, extractor_picks, sizeof extractor_picks / sizeof extractor_picks[0], MODEL_ROLE_PLAIN, {0}},
};
static const model_slot list_slots[] = {
    {"status", NULL, status_picks, sizeof status_picks / sizeof status_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"from_date", NULL, day_picks, sizeof day_picks / sizeof day_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"to_date", NULL, day_picks, sizeof day_picks / sizeof day_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"supplier", NULL, filter_picks, sizeof filter_picks / sizeof filter_picks[0], MODEL_ROLE_PLAIN, {0}},
    {"offset", NULL, offset_picks, sizeof offset_picks / sizeof offset_picks[0], MODEL_ROLE_PLAIN, {0}},
};
static const model_slot get_slots[] = {
    {"invoice_id", NULL, invoice_picks, sizeof invoice_picks / sizeof invoice_picks[0], MODEL_ROLE_INVOICE, {0}},
    {"md5", NULL, md5_picks, sizeof md5_picks / sizeof md5_picks[0], MODEL_ROLE_PLAIN, {0}},
};
static const model_slot invoice_slots[] = {
    {"invoice_id", "invoice_id: required.", invoice_picks, sizeof invoice_picks / sizeof invoice_picks[0], MODEL_ROLE_INVOICE, {0}},
};
static const model_slot link_slots[] = {
    {"invoice_id", "invoice_id: required.", invoice_picks, sizeof invoice_picks / sizeof invoice_picks[0], MODEL_ROLE_INVOICE, {0}},
    {"cash_entry_id", NULL, entry_picks, sizeof entry_picks / sizeof entry_picks[0], MODEL_ROLE_ENTRY, {0}},
    {"paid_elsewhere", NULL, note_picks, sizeof note_picks / sizeof note_picks[0], MODEL_ROLE_PLAIN, {0}},
};
static const model_slot mark_slots[] = {
    {"invoice_id", "invoice_id: required.", invoice_picks, sizeof invoice_picks / sizeof invoice_picks[0], MODEL_ROLE_INVOICE, {0}},
    {"reason", "reason: required.", note_picks, sizeof note_picks / sizeof note_picks[0], MODEL_ROLE_PLAIN, {0}},
};

const model_tool model_tools[MODEL_TOOLS] = {
    {file_slots, sizeof file_slots / sizeof file_slots[0], 0, NULL, 0, {0}},
    {waiting_slots, sizeof waiting_slots / sizeof waiting_slots[0], 0, NULL, 0, {0}},
    {reading_head, sizeof reading_head / sizeof reading_head[0], MODEL_VALUES, reading_tail,
     sizeof reading_tail / sizeof reading_tail[0], {0}},
    {list_slots, sizeof list_slots / sizeof list_slots[0], 0, NULL, 0, {0}},
    {get_slots, sizeof get_slots / sizeof get_slots[0], 0, NULL, 0, {0}},
    {invoice_slots, 1, MODEL_VALUES, NULL, 0, {0}},
    {link_slots, sizeof link_slots / sizeof link_slots[0], 0, NULL, 0, {0}},
    {invoice_slots, 1, 0, NULL, 0, {0}},
    {mark_slots, sizeof mark_slots / sizeof mark_slots[0], 0, NULL, 0, {0}},
};

uint8_t model_slot_count(uint16_t tool) {
    const model_tool *spec = &model_tools[tool];
    return (uint8_t)(spec->head_count + spec->values + spec->tail_count);
}

const model_slot *model_slot_at(uint16_t tool, uint8_t index) {
    const model_tool *spec = &model_tools[tool];
    if (index < spec->head_count) return &spec->head[index];
    if (index < spec->head_count + spec->values) return &value_slots[index - spec->head_count];
    return &spec->tail[index - spec->head_count - spec->values];
}

static const model_pick *pick_for(const model_slot *slot, uint8_t selector) {
    uint8_t mood = selector & 0x0Fu;
    uint8_t which = (uint8_t)((selector >> 4) % slot->count);
    if (slot->role == MODEL_ROLE_VALUE) return mood < 11u ? NULL : &slot->picks[which];
    if (slot->missing != NULL) return mood == 0u ? NULL : &slot->picks[which];
    return mood < 5u ? NULL : &slot->picks[which];
}

void invoices_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    memset(call, 0, sizeof *call);
    call->tool = (uint16_t)(tool % MODEL_TOOLS);
    call->bound = true;
    for (uint8_t index = 0; index < model_slot_count(call->tool); index++) {
        call->picks[index] = pick_for(model_slot_at(call->tool, index), selectors[index]);
    }
    call->unknown = (selectors[MODEL_SELECTORS - 1u] & 0x1Fu) == 0x1Fu;
    call->unknown_first = (selectors[MODEL_SELECTORS - 2u] & 1u) != 0u;
}

typedef struct json_out {
    char *json;
    size_t used;
    size_t capacity;
} json_out;

static void put_text(json_out *out, const char *text) {
    size_t length = strlen(text);
    if (out->used + length >= out->capacity) return;
    memcpy(out->json + out->used, text, length);
    out->used += length;
}

static void put_member(json_out *out, const model_slot *slot, const model_pick *pick) {
    if (out->used > 1u) put_text(out, ",");
    put_text(out, "\"");
    put_text(out, slot->name);
    put_text(out, "\":");
    put_text(out, pick->json);
}

uint32_t invoices_ask_model_json(const model_call *call, char *json, size_t capacity) {
    static const model_slot unknown = {"zz_extra", NULL, NULL, 0, MODEL_ROLE_PLAIN, {0}};
    static const model_pick one = {"1", NULL, 1, MODEL_GOOD, {0}};
    json_out out = {.json = json, .used = 0, .capacity = capacity};
    put_text(&out, "{");
    if (call->unknown && call->unknown_first) put_member(&out, &unknown, &one);
    for (uint8_t index = 0; index < model_slot_count(call->tool); index++) {
        const model_pick *pick = call->picks[index];
        if (pick != NULL) put_member(&out, model_slot_at(call->tool, index), pick);
    }
    if (call->unknown && !call->unknown_first) put_member(&out, &unknown, &one);
    put_text(&out, "}");
    json[out.used] = '\0';
    return (uint32_t)out.used;
}
