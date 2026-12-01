#include <string.h>

#include "systems/club/books/booktool/src/booktool_lines.h"

const char *booktool_field(booktool_line_reading_t *reading, const char *field) {
    core_buf_t name;
    if (!core_buf_init(&name, reading->field, sizeof reading->field)) return "lines";
    booktool_put(&name, "lines[");
    core_buf_put_u64(&name, reading->index);
    booktool_put(&name, "].");
    booktool_put(&name, field);
    return core_buf_cstr(&name);
}

static bool fail_field(booktool_line_reading_t *reading, const char *field, const char *words, core_buf_t *text) {
    booktool_put(text, booktool_field(reading, field));
    return booktool_fail(text, words);
}

static bool read_day(const json_value_t *item, booktool_line_reading_t *reading, const char *field, bool required,
                     int32_t *day, core_buf_t *text) {
    booktool_arg_t got = booktool_arg_day(item, field, booktool_field(reading, field), day, text);
    if (got == BOOKTOOL_ARG_ABSENT && required) return fail_field(reading, field, ": required.", text);
    return got != BOOKTOOL_ARG_BAD;
}

static bool read_amount(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                        core_buf_t *text) {
    const json_value_t *given = booktool_arg(item, "amount");
    if (given == NULL) return fail_field(reading, "amount", ": required.", text);
    if (booktool_cents(given, BANKBOOK_AMOUNT_MAX_CENTS, &line->amount_cents) && line->amount_cents != 0) return true;
    return fail_field(reading, "amount",
                      ": give an amount with at most two decimals, not 0, at most 1000000 in size.", text);
}

static bool read_ref(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                     core_buf_t *text) {
    const json_value_t *given = booktool_arg(item, "bank_ref");
    core_str_t ref;
    if (given == NULL) return fail_field(reading, "bank_ref", ": required.", text);
    if (json_get_str(given, &ref) && booktool_printable(ref) && booktool_ref_of(ref, line->bank_ref)) return true;
    return fail_field(reading, "bank_ref", ": give a UUID, 32 hex digits or a decimal id of up to 19 digits.", text);
}

static bool read_short(const json_value_t *item, booktool_line_reading_t *reading, const char *field, uint32_t min,
                       uint16_t *out, core_buf_t *text) {
    const json_value_t *given = booktool_arg(item, field);
    uint32_t value = 0;
    if (given == NULL) return true;
    if (booktool_whole_number(given, min, BOOKTOOL_SHORT_MAX, &value)) {
        *out = (uint16_t)value;
        return true;
    }
    booktool_put_bad_whole(text, booktool_field(reading, field), min, BOOKTOOL_SHORT_MAX);
    return false;
}

static bool read_seq(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                     core_buf_t *text) {
    if (booktool_arg(item, "seq") == NULL) return fail_field(reading, "seq", ": required.", text);
    return read_short(item, reading, "seq", 1, &line->seq, text);
}

static bool read_balance(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                         core_buf_t *text) {
    const char *name = booktool_field(reading, "balance_after");
    booktool_arg_t got = booktool_arg_balance(item, "balance_after", name, &line->balance_cents, text);
    if (got == BOOKTOOL_ARG_ABSENT) line->balance_cents = BANKBOOK_NO_BALANCE;
    return got != BOOKTOOL_ARG_BAD;
}

static bool read_kind(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                      core_buf_t *text) {
    const json_value_t *given = booktool_arg(item, "kind");
    core_str_t kind;
    if (given == NULL) return true;
    if (json_get_str(given, &kind) && bankbook_kind_from_name(kind, &line->kind)) return true;
    return fail_field(reading, "kind",
                      ": give one of unknown, card_settlement, fee, transfer_in, transfer_out, own_transfer, payout, "
                      "cash_deposit, cash_withdrawal, card_payment, tax, salary, interest, refund or other.",
                      text);
}

static bool read_required(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                          core_buf_t *text) {
    if (!read_day(item, reading, "booked_date", true, &line->booked_day, text)) return false;
    return read_amount(item, reading, line, text) && read_ref(item, reading, line, text) &&
           read_seq(item, reading, line, text);
}

static bool read_optional(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                          core_buf_t *text) {
    reading->has_value_date = booktool_arg(item, "value_date") != NULL;
    reading->has_night = booktool_arg(item, "night") != NULL;
    if (!read_day(item, reading, "value_date", false, &reading->value_day, text)) return false;
    if (!read_balance(item, reading, line, text) || !read_kind(item, reading, line, text)) return false;
    if (!read_short(item, reading, "subtype", 0, &line->subtype, text)) return false;
    if (!read_short(item, reading, "rows", 1, &line->rows, text)) return false;
    return read_day(item, reading, "night", false, &reading->night, text);
}

static bool within_week(int32_t day, int32_t booked_day) {
    int32_t apart = day > booked_day ? day - booked_day : booked_day - day;
    return apart <= BANKBOOK_VALUE_DAYS_MAX;
}

static bool days_fit(booktool_line_reading_t *reading, bankbook_line_t *line, core_buf_t *text) {
    static const char too_far[] = ": give a day at most 7 days from booked_date.";
    if (reading->has_value_date && reading->has_night) {
        return fail_field(reading, "night", ": give either value_date or night.", text);
    }
    if (line->rows > 1 && !reading->has_night) {
        return fail_field(reading, "night", ": required when rows is above 1.", text);
    }
    if (reading->has_value_date && !within_week(reading->value_day, line->booked_day)) {
        return fail_field(reading, "value_date", too_far, text);
    }
    if (reading->has_night && !within_week(reading->night, line->booked_day)) {
        return fail_field(reading, "night", too_far, text);
    }
    return true;
}

static void shape(const booktool_line_reading_t *reading, bankbook_line_t *line) {
    if (reading->has_night) {
        line->flags |= BANKBOOK_LINE_AGGREGATE;
        line->value_day = reading->night;
    } else if (reading->has_value_date && reading->value_day != line->booked_day) {
        line->value_day = reading->value_day;
    }
}

bool booktool_read_line(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                        booktool_line_texts_t *texts, core_buf_t *text) {
    static const char *const names[] = {"booked_date", "amount", "bank_ref", "seq",  "value_date", "balance_after",
                                        "kind",        "subtype", "rows",    "night", "name",       "reference",
                                        "party_account"};
    line->rows = 1;
    if (json_type(item) != JSON_OBJECT) return booktool_fail(text, "lines: give 1 to 50 lines.");
    if (!booktool_args_known(item, booktool_field(reading, ""), names, sizeof names / sizeof names[0], text)) {
        return false;
    }
    if (!read_required(item, reading, line, text) || !read_optional(item, reading, line, text)) return false;
    if (!booktool_line_texts(item, reading, line, texts, text) || !days_fit(reading, line, text)) return false;
    shape(reading, line);
    return true;
}
