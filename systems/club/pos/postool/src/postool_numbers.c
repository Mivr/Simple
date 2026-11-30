#include "systems/club/pos/postool/src/postool_internal.h"

enum { EURO_DIGITS_MAX = 4, CENT_DIGITS_MAX = 2, CENTS_DIGITS_MAX = 6, CENTS_PER_EURO = 100, ORDER_DIGITS_MAX = 4 };

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static bool refuse_eur(core_buf_t *text) {
    put_words(text, "price_eur must be euro with at most two decimals, from 0 to ");
    core_buf_put_u64(text, POS_PRICE_MAX_CENTS / CENTS_PER_EURO);
    put_words(text, ", for example 6.50");
    return false;
}

static bool refuse_cents(core_buf_t *text) {
    put_words(text, "price_cents must be whole cents from 0 to ");
    core_buf_put_u64(text, POS_PRICE_MAX_CENTS);
    put_words(text, ", for example 650 for 6.50 EUR");
    return false;
}

static size_t leading_digits(core_str_t text, size_t from, size_t most, uint32_t *value) {
    size_t count = 0;
    *value = 0;
    while (from + count < text.len && count <= most) {
        char digit = text.ptr[from + count];
        if (digit < '0' || digit > '9') break;
        *value = *value * 10u + (uint32_t)(digit - '0');
        count++;
    }
    return count;
}

static bool euro_to_cents(core_str_t euro, int32_t *cents) {
    uint32_t whole, part = 0;
    size_t used = leading_digits(euro, 0, EURO_DIGITS_MAX, &whole), decimals = 0;
    if (used == 0 || used > EURO_DIGITS_MAX) return false;
    if (used < euro.len) {
        if (euro.ptr[used] != '.') return false;
        decimals = leading_digits(euro, used + 1, CENT_DIGITS_MAX, &part);
        if (decimals == 0 || decimals > CENT_DIGITS_MAX || used + 1 + decimals != euro.len) return false;
    }
    if (decimals == 1) part *= 10u;
    whole = whole * CENTS_PER_EURO + part;
    if (whole > POS_PRICE_MAX_CENTS) return false;
    *cents = (int32_t)whole;
    return true;
}

bool postool_parse_price_eur(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    core_str_t euro;
    if (!json_get_str(value, &euro) && !json_number_text(value, &euro)) return refuse_eur(text);
    if (!euro_to_cents(euro, &args->price_cents)) return refuse_eur(text);
    args->has_eur = true;
    return true;
}

bool postool_parse_price_cents(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    core_str_t written;
    uint32_t cents;
    if (!json_number_text(value, &written)) return refuse_cents(text);
    if (leading_digits(written, 0, CENTS_DIGITS_MAX, &cents) != written.len || written.len > CENTS_DIGITS_MAX) {
        return refuse_cents(text);
    }
    if (written.len == 0 || cents > POS_PRICE_MAX_CENTS) return refuse_cents(text);
    args->price_cents = (int32_t)cents;
    args->has_cents = true;
    return true;
}

static bool positive(const json_value_t *value, uint32_t *out) {
    uint64_t number;
    if (!json_get_u64(value, &number) || number == 0 || number > UINT32_MAX) return false;
    *out = (uint32_t)number;
    return true;
}

bool postool_parse_tax_group(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    if (positive(value, &args->tax_group)) return true;
    put_words(text, "tax_group must be a positive integer");
    return false;
}

bool postool_parse_unit(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    if (positive(value, &args->unit)) return true;
    put_words(text, "unit must be a positive integer");
    return false;
}

static bool offset_up_to(const json_value_t *value, uint32_t most, postool_args_t *args, core_buf_t *text) {
    uint64_t number;
    if (json_get_u64(value, &number) && number <= most) {
        args->offset = (uint32_t)number;
        return true;
    }
    put_words(text, "offset must be a whole number from 0 to ");
    core_buf_put_u64(text, most);
    return false;
}

bool postool_parse_products_offset(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    return offset_up_to(value, POS_ITEMS_CAP, args, text);
}

bool postool_parse_changes_offset(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    return offset_up_to(value, POS_CHANGES_CAP, args, text);
}

bool postool_parse_order(const json_value_t *value, postool_args_t *args, core_buf_t *text) {
    core_str_t written;
    uint32_t order = 0;
    bool ok = json_number_text(value, &written) && written.len != 0 && written.len <= ORDER_DIGITS_MAX &&
              leading_digits(written, 0, ORDER_DIGITS_MAX, &order) == written.len && order <= POS_CATEGORY_ORDER_MAX;
    if (!ok) {
        put_words(text, "order must be a whole number from 0 to ");
        core_buf_put_u64(text, POS_CATEGORY_ORDER_MAX);
        return false;
    }
    args->order = (uint16_t)order;
    args->has_order = true;
    return true;
}
