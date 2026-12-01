#include <string.h>

#include "systems/club/books/booktool/src/booktool_account.h"

static const char *const kind_names[] = {"bank", "payment_institution", "acquirer_wallet", "other"};

static bool label_byte(char byte, bool first) {
    bool letter = byte >= 'a' && byte <= 'z';
    if (first) return letter;
    return letter || (byte >= '0' && byte <= '9') || byte == '-';
}

static bool label_ok(core_str_t label) {
    size_t position;
    if (label.len == 0 || label.len > BANKBOOK_LABEL_MAX) return false;
    for (position = 0; position < label.len; position++) {
        if (!label_byte(label.ptr[position], position == 0)) return false;
    }
    return true;
}

static bool read_label(const json_value_t *args, booktool_account_args_t *out, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "label");
    core_str_t label;
    if (given == NULL) return true;
    if (!json_get_str(given, &label) || !label_ok(label)) {
        return booktool_fail(text, "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.");
    }
    memcpy(out->record.label, label.ptr, label.len);
    out->record.label_len = (uint8_t)label.len;
    out->has_label = true;
    return true;
}

static bool read_kind(const json_value_t *args, booktool_account_args_t *out, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "kind");
    core_str_t kind;
    size_t position;
    if (given == NULL) return true;
    if (json_get_str(given, &kind)) {
        for (position = 0; position < sizeof kind_names / sizeof kind_names[0]; position++) {
            if (!core_str_eq(kind, core_str_from_cstr(kind_names[position]))) continue;
            out->record.kind = (uint8_t)(position + 1u);
            out->has_kind = true;
            return true;
        }
    }
    return booktool_fail(text, "kind: give bank, payment_institution, acquirer_wallet or other.");
}

static bool read_currency(const json_value_t *args, booktool_account_args_t *out, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "currency");
    core_str_t code;
    if (given == NULL) return true;
    if (json_get_str(given, &code) && invoices_currency_from_code(code, &out->record.currency)) {
        out->has_currency = true;
        return true;
    }
    return booktool_fail(text,
                         "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.");
}

static bool read_iban(const json_value_t *args, booktool_account_args_t *out, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "iban");
    core_str_t raw;
    size_t length = 0;
    if (given == NULL) return true;
    if (json_get_str(given, &raw) && raw.len <= BOOKTOOL_IBAN_TEXT_MAX) {
        length = booktool_compact(raw, out->record.iban, sizeof out->record.iban);
    }
    if (length < BANKBOOK_IBAN_MIN) {
        memset(out->record.iban, 0, sizeof out->record.iban);
        return booktool_fail(text, "iban: give 15 to 34 letters and digits; spaces are removed.");
    }
    out->record.iban_len = (uint8_t)length;
    out->has_iban = true;
    return true;
}

static bool read_closed(const json_value_t *args, booktool_account_args_t *out, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "closed_date");
    core_str_t empty;
    if (given == NULL) return true;
    out->has_closed = true;
    if (json_get_str(given, &empty) && empty.len == 0) return true;
    return booktool_arg_day(args, "closed_date", "closed_date", &out->record.closed_day, text) == BOOKTOOL_ARG_GIVEN;
}

static bool read_opened(const json_value_t *args, booktool_account_args_t *out, core_buf_t *text) {
    booktool_arg_t got = booktool_arg_day(args, "opened_date", "opened_date", &out->record.opened_day, text);
    out->has_opened = got == BOOKTOOL_ARG_GIVEN;
    return got != BOOKTOOL_ARG_BAD;
}

bool booktool_account_args(const booktool_run_t *run, const json_value_t *args, booktool_account_args_t *out,
                           core_buf_t *text) {
    static const char *const names[] = {"account", "label", "kind", "currency", "iban", "opened_date", "closed_date"};
    memset(out, 0, sizeof *out);
    if (!booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    if (booktool_arg_account(run, args, &out->account, text) == BOOKTOOL_ARG_BAD) return false;
    if (!read_label(args, out, text) || !read_kind(args, out, text) || !read_currency(args, out, text)) return false;
    return read_iban(args, out, text) && read_opened(args, out, text) && read_closed(args, out, text);
}
