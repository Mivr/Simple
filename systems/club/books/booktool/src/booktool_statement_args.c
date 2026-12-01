#include <string.h>

#include "systems/club/books/booktool/src/booktool_statement.h"

enum { NIBBLE_BITS = 4, HEX_LETTER_BASE = 10 };

static int hex_value(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'a' && digit <= 'f') return digit - 'a' + HEX_LETTER_BASE;
    if (digit >= 'A' && digit <= 'F') return digit - 'A' + HEX_LETTER_BASE;
    return -1;
}

static bool md5_from(core_str_t hex, uint8_t out[BANKBOOK_CHECKSUM_BYTES]) {
    size_t position;
    if (hex.len != BOOKTOOL_MD5_DIGITS) return false;
    for (position = 0; position < BANKBOOK_CHECKSUM_BYTES; position++) {
        int high = hex_value(hex.ptr[2u * position]), low = hex_value(hex.ptr[2u * position + 1u]);
        if (high < 0 || low < 0) return false;
        out[position] = (uint8_t)((high << NIBBLE_BITS) | low);
    }
    return true;
}

static bool read_account(const booktool_run_t *run, const json_value_t *args, booktool_statement_args_t *out,
                         core_buf_t *text) {
    booktool_arg_t got = booktool_arg_account(run, args, &out->account, text);
    if (got == BOOKTOOL_ARG_ABSENT) return booktool_required("account", text);
    return got == BOOKTOOL_ARG_GIVEN;
}

static bool read_statement(const booktool_run_t *run, const json_value_t *args, booktool_statement_args_t *out,
                           core_buf_t *text) {
    booktool_arg_t got = booktool_arg_statement(run, args, &out->statement, text);
    const bankbook_statement_t *held = bankbook_statement(run->book, out->statement);
    if (got != BOOKTOOL_ARG_GIVEN) return got == BOOKTOOL_ARG_ABSENT;
    if (held != NULL && held->account == out->account) return true;
    booktool_put_no_statement(text, out->statement);
    return false;
}

static bool read_days(const json_value_t *args, booktool_statement_args_t *out, core_buf_t *text) {
    booktool_arg_t from = booktool_arg_day(args, "from_date", "from_date", &out->from_day, text), to;
    if (from == BOOKTOOL_ARG_BAD) return false;
    to = booktool_arg_day(args, "to_date", "to_date", &out->to_day, text);
    out->has_from = from == BOOKTOOL_ARG_GIVEN;
    out->has_to = to == BOOKTOOL_ARG_GIVEN;
    return to != BOOKTOOL_ARG_BAD;
}

static bool read_balances(const json_value_t *args, booktool_statement_args_t *out, core_buf_t *text) {
    booktool_arg_t opening = booktool_arg_balance(args, "opening", "opening", &out->opening_cents, text), closing;
    if (opening == BOOKTOOL_ARG_BAD) return false;
    closing = booktool_arg_balance(args, "closing", "closing", &out->closing_cents, text);
    out->has_opening = opening == BOOKTOOL_ARG_GIVEN;
    out->has_closing = closing == BOOKTOOL_ARG_GIVEN;
    return closing != BOOKTOOL_ARG_BAD;
}

static bool read_count_and_md5(const json_value_t *args, booktool_statement_args_t *out, core_buf_t *text) {
    const json_value_t *count = booktool_arg(args, "line_count"), *md5 = booktool_arg(args, "md5");
    core_str_t hex;
    if (count != NULL && !booktool_whole_number(count, 0, BOOKTOOL_LINE_COUNT_MAX, &out->line_count)) {
        booktool_put_bad_whole(text, "line_count", 0, BOOKTOOL_LINE_COUNT_MAX);
        return false;
    }
    out->has_count = count != NULL;
    if (md5 == NULL) return true;
    if (!json_get_str(md5, &hex) || !md5_from(hex, out->md5)) return booktool_fail(text, "md5: give 32 hex digits.");
    out->has_md5 = true;
    return true;
}

static bool read_entered(const json_value_t *args, booktool_statement_args_t *out, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "entered");
    core_str_t entered;
    if (given == NULL) return true;
    if (json_get_str(given, &entered) && core_str_eq(entered, core_str_from_cstr("file"))) {
        out->entered = BANKBOOK_SOURCE_FILE;
    } else if (json_get_str(given, &entered) && core_str_eq(entered, core_str_from_cstr("typed"))) {
        out->entered = BANKBOOK_SOURCE_TYPED;
    } else {
        return booktool_fail(text, "entered: give file or typed.");
    }
    return true;
}

static bool read_files(const booktool_run_t *run, const json_value_t *args, booktool_statement_args_t *out,
                       core_buf_t *text) {
    if (booktool_arg_file(run, args, "file_id", &out->file, text) == BOOKTOOL_ARG_BAD) return false;
    if (!read_entered(args, out, text)) return false;
    return booktool_arg_file(run, args, "source_file_id", &out->source_file, text) != BOOKTOOL_ARG_BAD;
}

static bool only_file(const booktool_statement_args_t *given, core_buf_t *text) {
    if (given->file == 0) return booktool_required("file_id", text);
    if (given->has_from || given->has_to || given->has_opening || given->has_closing || given->has_count ||
        given->has_md5 || given->entered != 0 || given->source_file != 0) {
        return booktool_fail(text, "statement_id: give only account and file_id with statement_id.");
    }
    return true;
}

static bool range_ready(const booktool_statement_args_t *given, core_buf_t *text) {
    if (!given->has_from) return booktool_required("from_date", text);
    if (!given->has_to) return booktool_required("to_date", text);
    if (!given->has_opening) return booktool_required("opening", text);
    if (!given->has_closing) return booktool_required("closing", text);
    if (!given->has_count) return booktool_required("line_count", text);
    if (given->to_day < given->from_day) return booktool_fail(text, "to_date: must not be before from_date.");
    if (given->to_day - given->from_day >= BOOKTOOL_STATEMENT_RANGE_DAYS) {
        return booktool_fail(text, "to_date: give at most 400 days from from_date.");
    }
    return true;
}

static bool entered_ready(booktool_statement_args_t *given, core_buf_t *text) {
    if (given->entered == 0) given->entered = given->has_md5 ? BANKBOOK_SOURCE_FILE : BANKBOOK_SOURCE_TYPED;
    if (given->entered == BANKBOOK_SOURCE_FILE && !given->has_md5) {
        return booktool_fail(text, "md5: required with entered file.");
    }
    if (given->entered == BANKBOOK_SOURCE_TYPED && given->has_md5) {
        return booktool_fail(text, "md5: not with entered typed.");
    }
    return true;
}

bool booktool_statement_args(const booktool_run_t *run, const json_value_t *args, booktool_statement_args_t *out,
                             core_buf_t *text) {
    static const char *const names[] = {"account", "statement_id", "from_date", "to_date",
                                        "opening", "closing",      "line_count", "md5",
                                        "file_id", "entered",      "source_file_id"};
    memset(out, 0, sizeof *out);
    if (!booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    if (!read_account(run, args, out, text) || !read_statement(run, args, out, text)) return false;
    if (!read_days(args, out, text) || !read_balances(args, out, text)) return false;
    if (!read_count_and_md5(args, out, text) || !read_files(run, args, out, text)) return false;
    if (out->statement != 0) return only_file(out, text);
    return range_ready(out, text) && entered_ready(out, text);
}
