#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/view_list/tests/view_list_model.h"

static const char *const field_names[] = {
    "", "supplier_name", "supplier_eik", "supplier_vat_number", "iban", "bic", "invoice_number", "issue_date",
    "tax_event_date", "due_date", "net", "vat", "gross", "currency", "payment_method", "document_kind", "paid_on_document",
    "path", "drive_file_id", "reader_note", "note"};

core_str_t model_field_name(uint8_t field) {
    if (field == 0 || field >= sizeof field_names / sizeof field_names[0]) return (core_str_t){NULL, 0};
    return core_str_from_cstr(field_names[field]);
}

void view_list_model_put_bytes(model_text *text, const void *bytes, size_t count) {
    if (count > 0 && text->len + count <= MODEL_CAP) memcpy(text->bytes + text->len, bytes, count);
    if (text->len + count <= MODEL_CAP) text->len += count;
}

void view_list_model_put(model_text *text, const char *literal) {
    view_list_model_put_bytes(text, literal, strlen(literal));
}

void view_list_model_put_str(model_text *text, core_str_t value) {
    view_list_model_put_bytes(text, value.ptr, value.len);
}

void model_put_u64(model_text *text, uint64_t value) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    while (count > 0) view_list_model_put_bytes(text, &digits[--count], 1);
}

void view_list_model_put_cents(model_text *text, int64_t cents) {
    uint64_t size = cents < 0 ? 0u - (uint64_t)cents : (uint64_t)cents;
    char decimals[2] = {(char)('0' + (size % 100u) / 10u), (char)('0' + size % 10u)};
    if (cents < 0) view_list_model_put(text, "-");
    model_put_u64(text, size / 100u);
    view_list_model_put(text, ".");
    view_list_model_put_bytes(text, decimals, 2);
}

void model_put_euro(model_text *text, int64_t cents) {
    view_list_model_put_cents(text, cents);
    view_list_model_put(text, " EUR");
}

void model_put_date(model_text *text, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    int64_t clamped = day < 0 ? 0 : (day > 84005 ? 84005 : day);
    size_t length = eutime_day_to_text((int32_t)clamped, shown, sizeof shown);
    view_list_model_put_bytes(text, shown, length);
}

void model_put_time(model_text *text, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : (utc > (int64_t)84005 * 86400 ? (int64_t)84005 * 86400 : utc);
    int32_t day = eutime_local_day(clamped, 7200);
    int64_t second = clamped + eutime_offset_s(clamped, 7200) - (int64_t)day * 86400;
    char clock[6] = {(char)('0' + (second / 3600 / 10) % 10), (char)('0' + (second / 3600) % 10), ':',
                     (char)('0' + ((second % 3600) / 60) / 10), (char)('0' + ((second % 3600) / 60) % 10), 0};
    model_put_date(text, day);
    view_list_model_put(text, " ");
    view_list_model_put_bytes(text, clock, 5);
}

static const struct {
    uint16_t number;
    const char *code;
} model_currencies[] = {{978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
                        {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"}};

void model_put_currency(model_text *text, uint16_t currency) {
    char digits[3] = {(char)('0' + (currency / 100) % 10), (char)('0' + (currency / 10) % 10), (char)('0' + currency % 10)};
    if (currency == 0) {
        view_list_model_put(text, "(currency not read)");
        return;
    }
    for (size_t row = 0; row < sizeof model_currencies / sizeof model_currencies[0]; row++) {
        if (model_currencies[row].number == currency) {
            view_list_model_put(text, model_currencies[row].code);
            return;
        }
    }
    view_list_model_put_bytes(text, digits, 3);
}

void model_put_amount(model_text *text, int64_t cents, uint16_t currency, bool with_euro) {
    int64_t euro = 0;
    view_list_model_put_cents(text, cents);
    view_list_model_put(text, " ");
    model_put_currency(text, currency);
    if (!with_euro || currency == 978 || !euro_from_cents(cents, currency, &euro)) return;
    view_list_model_put(text, " (");
    model_put_euro(text, euro);
    view_list_model_put(text, ")");
}

void model_put_hex(model_text *text, const uint8_t *bytes, size_t count) {
    const char *digits = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        view_list_model_put_bytes(text, &digits[bytes[index] >> 4], 1);
        view_list_model_put_bytes(text, &digits[bytes[index] & 15u], 1);
    }
}

void model_put_count(model_text *text, uint64_t count, const char *one, const char *many) {
    model_put_u64(text, count);
    view_list_model_put(text, " ");
    view_list_model_put(text, count == 1u ? one : many);
}

void model_put_or(model_text *text, core_str_t value, bool missing, const char *fallback) {
    if (missing) {
        view_list_model_put(text, "(incomplete)");
    } else if (value.len > 0) {
        view_list_model_put_str(text, value);
    } else {
        view_list_model_put(text, fallback);
    }
}

void model_put_person(model_text *text, const model_world *world, uint32_t person) {
    core_str_t name = money_venue_person_name(world->venue, person);
    if (name.len > 0) {
        view_list_model_put_str(text, name);
        return;
    }
    view_list_model_put(text, "person ");
    model_put_u64(text, person);
}

void model_put_names(model_text *text, uint32_t fields) {
    bool first = true;
    for (uint8_t field = 1; field <= 20u; field++) {
        if ((fields & (1u << (field - 1u))) == 0) continue;
        if (!first) view_list_model_put(text, ", ");
        view_list_model_put_str(text, model_field_name(field));
        first = false;
    }
}

core_str_t model_slot_text(const model_world *world, uint32_t invoice, uint8_t field) {
    core_str_t text = money_invoices_text_of(world->invoices, invoice, field);
    size_t limit = 0;
    if (field == 1) limit = 120;
    if (field == 3) limit = 14;
    if (field == 6) limit = 32;
    if (field == 17) limit = 255;
    if (field == 18) limit = 64;
    if (field == 19 || field == 20) limit = 160;
    if (text.len > limit) text.len = limit;
    return text;
}
