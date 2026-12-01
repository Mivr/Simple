#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_internal.h"

static bool all_digits(core_str_t given) {
    size_t position;
    for (position = 0; position < given.len; position++) {
        if (given.ptr[position] < '0' || given.ptr[position] > '9') return false;
    }
    return given.len > 0;
}

static uint8_t account_by_id(const bankbook_slice_t *book, core_str_t given) {
    uint32_t number = 0;
    size_t position;
    for (position = 0; position < given.len; position++) number = number * 10u + (uint32_t)(given.ptr[position] - '0');
    if (number == 0 || number > BANKBOOK_ACCOUNTS_CAP || bankbook_account(book, (uint8_t)number) == NULL) return 0;
    return (uint8_t)number;
}

static uint8_t account_named(const bankbook_slice_t *book, core_str_t given) {
    if (given.len == 0 || given.len > BANKBOOK_LABEL_MAX) return 0;
    if (all_digits(given)) return account_by_id(book, given);
    return bankbook_account_by_label(book, given);
}

booktool_arg_t booktool_arg_account(const booktool_run_t *run, const json_value_t *args, uint8_t *account,
                                    core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "account");
    core_str_t named;
    *account = 0;
    if (given == NULL) return BOOKTOOL_ARG_ABSENT;
    if (json_get_str(given, &named)) *account = account_named(run->book, named);
    if (*account != 0) return BOOKTOOL_ARG_GIVEN;
    booktool_put_line(text, "account: give an account label or id from accounts.");
    return BOOKTOOL_ARG_BAD;
}

booktool_arg_t booktool_arg_file(const booktool_run_t *run, const json_value_t *args, const char *name,
                                 uint32_t *file, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, name);
    *file = 0;
    if (given == NULL) return BOOKTOOL_ARG_ABSENT;
    if (!booktool_whole_number(given, 1, BOOKTOOL_FILE_MAX, file)) {
        booktool_put_bad_whole(text, name, 1, BOOKTOOL_FILE_MAX);
        return BOOKTOOL_ARG_BAD;
    }
    if (run->invoices != NULL && invoices_exists(run->invoices, *file)) return BOOKTOOL_ARG_GIVEN;
    booktool_put(text, name);
    booktool_put(text, ": no file ");
    core_buf_put_u64(text, *file);
    booktool_put_line(text, ".");
    return BOOKTOOL_ARG_BAD;
}

void booktool_put_no_statement(core_buf_t *text, uint32_t statement) {
    booktool_put(text, "statement_id: no statement ");
    core_buf_put_u64(text, statement);
    booktool_put_line(text, ".");
}

booktool_arg_t booktool_arg_statement(const booktool_run_t *run, const json_value_t *args, uint16_t *statement,
                                      core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "statement_id");
    uint32_t read = 0;
    *statement = 0;
    if (given == NULL) return BOOKTOOL_ARG_ABSENT;
    if (!booktool_whole_number(given, 1, BANKBOOK_STATEMENTS_CAP, &read)) {
        booktool_put_bad_whole(text, "statement_id", 1, BANKBOOK_STATEMENTS_CAP);
        return BOOKTOOL_ARG_BAD;
    }
    *statement = (uint16_t)read;
    if (bankbook_statement(run->book, *statement) != NULL) return BOOKTOOL_ARG_GIVEN;
    booktool_put_no_statement(text, read);
    return BOOKTOOL_ARG_BAD;
}

static char upper(char byte) {
    return byte >= 'a' && byte <= 'z' ? (char)(byte - 'a' + 'A') : byte;
}

static bool letter_or_digit(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9');
}

size_t booktool_compact(core_str_t raw, char *out, size_t cap) {
    size_t position, written = 0;
    for (position = 0; position < raw.len; position++) {
        char byte = upper(raw.ptr[position]);
        if (byte == ' ') continue;
        if (!letter_or_digit(byte) || written == cap) return 0;
        out[written++] = byte;
    }
    return written;
}

int32_t booktool_first_closed_month(const booktool_run_t *run, int32_t from_day, int32_t to_day) {
    int32_t month = eutime_month_first(from_day);
    if (run->months == NULL || month == 0) return 0;
    while (month != 0 && month <= to_day) {
        if (monthend_month_closed(run->months, month)) return month;
        month = eutime_month_next(month);
    }
    return 0;
}
