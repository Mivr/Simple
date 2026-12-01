#include "systems/club/books/closetool/src/closetool_report_args.h"

enum { RATE_TEXT_MIN = 4, RATE_TEXT_MAX = 5, RATE_DECIMALS = 2 };

static const char *const rate_names[FISCAL_RATES] = {"rate_a", "rate_b", "rate_v", "rate_g"};

static bool figure_index(uint8_t kind, core_str_t key, uint8_t *index) {
    uint8_t position;
    for (position = 0; position < FISCAL_AMOUNTS; position++) {
        if (core_str_eq(key, core_str_from_cstr(closetool_figure_word(kind, position)))) {
            *index = position;
            return true;
        }
    }
    return false;
}

static bool rate_index(core_str_t key, uint8_t *index) {
    uint8_t position;
    for (position = 0; position < FISCAL_RATES; position++) {
        if (core_str_eq(key, core_str_from_cstr(rate_names[position]))) {
            *index = position;
            return true;
        }
    }
    return false;
}

static bool digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool rate_of(const json_value_t *value, uint16_t *rate) {
    core_str_t shown;
    uint32_t hundredths = 0;
    size_t position, point;
    if (!json_get_str(value, &shown) || shown.len < RATE_TEXT_MIN || shown.len > RATE_TEXT_MAX) return false;
    point = shown.len - RATE_DECIMALS - 1u;
    if (shown.ptr[point] != '.') return false;
    for (position = 0; position < shown.len; position++) {
        if (position == point) continue;
        if (!digit(shown.ptr[position])) return false;
        hundredths = hundredths * 10u + (uint32_t)(shown.ptr[position] - '0');
    }
    if (hundredths > FISCAL_RATE_MAX) return false;
    *rate = (uint16_t)hundredths;
    return true;
}

static void put_key(core_buf_t *text, core_str_t key) {
    closetool_put(text, "figures.");
    closetool_put_arg_name(text, key);
}

static bool not_part(core_buf_t *text, core_str_t key, uint8_t kind) {
    put_key(text, key);
    closetool_put(text, ": not part of a ");
    closetool_put(text, closetool_kind_word(kind));
    return closetool_fail(text, " report.");
}

static bool read_rate(core_str_t key, const json_value_t *value, uint8_t index, closetool_report_args_t *out,
                      core_buf_t *text) {
    if (out->kind != FISCAL_REPORT_VAT) return not_part(text, key, out->kind);
    if (rate_of(value, &out->rates[index])) return true;
    put_key(text, key);
    return closetool_fail(text, ": give a percent from 0.00 to 25.00 with two decimals.");
}

static bool read_figure(core_str_t key, const json_value_t *value, closetool_report_args_t *out, core_buf_t *text) {
    uint8_t index = 0;
    if (rate_index(key, &index)) return read_rate(key, value, index, out, text);
    if (!figure_index(out->kind, key, &index)) return not_part(text, key, out->kind);
    if (closetool_cents(value, FISCAL_AMOUNT_MAX_CENTS, &out->amounts[index])) return true;
    put_key(text, key);
    return closetool_fail(text, ": give an amount with at most two decimals, at most 100000000 in size.");
}

bool closetool_read_figures(const json_value_t *args, closetool_report_args_t *out, core_buf_t *text) {
    const json_value_t *figures = closetool_arg(args, "figures");
    size_t position;
    if (figures == NULL) return true;
    if (json_type(figures) != JSON_OBJECT) return closetool_fail(text, "figures: give an object of the report's figures.");
    for (position = 0; position < json_len(figures); position++) {
        if (!read_figure(json_key_at(figures, position), json_at(figures, position), out, text)) return false;
    }
    return true;
}

static bool bad_review(core_buf_t *text, uint8_t kind) {
    closetool_put(text, "review: give at most 5 different figure names of a ");
    closetool_put(text, closetool_kind_word(kind));
    return closetool_fail(text, " report.");
}

bool closetool_read_review(const json_value_t *args, closetool_report_args_t *out, core_buf_t *text) {
    const json_value_t *review = closetool_arg(args, "review");
    size_t position;
    if (review == NULL) return true;
    if (json_type(review) != JSON_ARRAY || json_len(review) > CLOSETOOL_REVIEW_MAX) return bad_review(text, out->kind);
    for (position = 0; position < json_len(review); position++) {
        core_str_t name;
        uint8_t index = 0, bit;
        if (!json_get_str(json_at(review, position), &name) || !figure_index(out->kind, name, &index)) {
            return bad_review(text, out->kind);
        }
        bit = (uint8_t)(1u << index);
        if ((out->review & bit) != 0) return bad_review(text, out->kind);
        out->review |= bit;
    }
    return true;
}
