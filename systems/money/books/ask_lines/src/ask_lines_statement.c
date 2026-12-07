#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

enum { ASK_LINES_NIBBLE_BITS = 4, ASK_LINES_HEX_LETTER = 10 };

typedef struct ask_lines_statement_args {
    books_submit_statement request;
    bool has_from;
    bool has_to;
    bool has_opening;
    bool has_closing;
    bool has_count;
    bool has_md5;
    uint8_t entered;
} ask_lines_statement_args;

static const char *const ask_lines_entered_words[] = {"file", "typed"};
static const args_keys ask_lines_entered = {.names = ask_lines_entered_words, .count = 2};

static uint8_t ask_lines_nibble(char digit) {
    if (digit >= '0' && digit <= '9') return (uint8_t)(digit - '0');
    if (digit >= 'a' && digit <= 'f') return (uint8_t)(digit - 'a' + ASK_LINES_HEX_LETTER);
    return (uint8_t)(digit - 'A' + ASK_LINES_HEX_LETTER);
}

static void ask_lines_md5(args_reader *reader, ask_lines_statement_args *given) {
    args_field field = {.name = "md5", .wrong = "md5: give 32 hex digits."};
    core_str_t hex = {NULL, 0};
    if (argcode_md5(reader, &field, &hex) != ARGS_GIVEN) return;
    for (size_t place = 0; place < BOOKS_CHECKSUM_BYTES; place++) {
        uint8_t high = ask_lines_nibble(hex.ptr[2u * place]), low = ask_lines_nibble(hex.ptr[2u * place + 1u]);
        given->request.checksum[place] = (uint8_t)((high << ASK_LINES_NIBBLE_BITS) | low);
    }
    given->has_md5 = true;
}

static void ask_lines_owned(const ask_lines_run *run, ask_lines_statement_args *given) {
    const books_bankbook_statement_set *held = NULL;
    if (ask_lines_statement(run, &given->request.statement) != ARGS_GIVEN) return;
    held = bankbook_statement(run->books->book, given->request.statement);
    if (held != NULL && held->account == given->request.account) return;
    ask_lines_fail_number(run->reader, "statement_id: no statement ", given->request.statement, ".");
}

static void ask_lines_statement_days(args_reader *reader, ask_lines_statement_args *given) {
    books_submit_statement *request = &given->request;
    given->has_from = ask_lines_day(reader, "", "from_date", &request->from_day) == ARGS_GIVEN;
    given->has_to = ask_lines_day(reader, "", "to_date", &request->to_day) == ARGS_GIVEN;
    given->has_opening = ask_lines_balance(reader, "", "opening", &request->opening_cents) == ARGS_GIVEN;
    given->has_closing = ask_lines_balance(reader, "", "closing", &request->closing_cents) == ARGS_GIVEN;
}

static void ask_lines_count(args_reader *reader, ask_lines_statement_args *given) {
    args_field field = {.name = "line_count", .wrong = "line_count: give a whole number from 0 to 8192.", .low = 0,
                        .high = BOOKS_LINE_COUNT_MAX};
    uint64_t count = 0;
    given->has_count = args_u64(reader, &field, &count) == ARGS_GIVEN;
    given->request.n_lines = (uint32_t)count;
}

static void ask_lines_files(const ask_lines_run *run, ask_lines_statement_args *given) {
    args_field field = {.name = "entered", .wrong = "entered: give file or typed."};
    argpick_choice choice = {.words = &ask_lines_entered};
    (void)ask_lines_file(run, "file_id", &given->request.file);
    if (argpick_exact_word(run->reader, &field, &choice) == ARGS_GIVEN) given->entered = (uint8_t)(choice.choice + 1u);
    (void)ask_lines_file(run, "source_file_id", &given->request.source_file);
}

static void ask_lines_only_file(args_reader *reader, const ask_lines_statement_args *given) {
    if (given->request.file == 0u) args_fail(reader, "file_id: required.");
    if (given->has_from || given->has_to || given->has_opening || given->has_closing || given->has_count ||
        given->has_md5 || given->entered != 0u || given->request.source_file != 0u) {
        args_fail(reader, "statement_id: give only account and file_id with statement_id.");
    }
}

static void ask_lines_needed(args_reader *reader, const ask_lines_statement_args *given) {
    if (!given->has_from) args_fail(reader, "from_date: required.");
    if (!given->has_to) args_fail(reader, "to_date: required.");
    if (!given->has_opening) args_fail(reader, "opening: required.");
    if (!given->has_closing) args_fail(reader, "closing: required.");
    if (!given->has_count) args_fail(reader, "line_count: required.");
}

static void ask_lines_range_ready(args_reader *reader, ask_lines_statement_args *given) {
    const books_submit_statement *request = &given->request;
    ask_lines_needed(reader, given);
    if (args_failing(reader)) return;
    if (request->to_day < request->from_day) args_fail(reader, "to_date: must not be before from_date.");
    if (request->to_day - request->from_day >= ASK_LINES_STATEMENT_DAYS) {
        args_fail(reader, "to_date: give at most 400 days from from_date.");
    }
    if (given->entered == 0u) given->entered = given->has_md5 ? BOOKS_STATEMENT_FILE : BOOKS_STATEMENT_TYPED;
    if (given->entered == BOOKS_STATEMENT_FILE && !given->has_md5) args_fail(reader, "md5: required with entered file.");
    if (given->entered == BOOKS_STATEMENT_TYPED && given->has_md5) args_fail(reader, "md5: not with entered typed.");
}

static void ask_lines_statement_args_of(const ask_lines_run *run, ask_lines_statement_args *given) {
    static const char *const names[] = {"account", "statement_id", "from_date", "to_date",  "opening",       "closing",
                                        "line_count", "md5",       "file_id",   "entered", "source_file_id"};
    args_field account = {.name = "account", .missing = "account: required."};
    const json_value_t *value = NULL;
    ask_lines_known(run, names, sizeof names / sizeof names[0]);
    if (args_presence(run->reader, &account, &value) == ARGS_GIVEN) (void)ask_lines_account(run, &given->request.account);
    ask_lines_owned(run, given);
    ask_lines_statement_days(run->reader, given);
    ask_lines_count(run->reader, given);
    ask_lines_md5(run->reader, given);
    ask_lines_files(run, given);
    if (given->request.statement != 0u) ask_lines_only_file(run->reader, given);
    if (given->request.statement == 0u) ask_lines_range_ready(run->reader, given);
}

void ask_lines_submit_statement(const ask_lines_run *run) {
    ask_lines_statement_args given;
    memset(&given, 0, sizeof given);
    given.request.call = *run->call;
    ask_lines_statement_args_of(run, &given);
    if (ask_lines_refused(run)) return;
    if (given.request.statement == 0u) given.request.source = given.entered;
    if (given.request.source_file == given.request.file) given.request.source_file = 0;
    (void)ask_lines_emit_books_submit_statement(run->out, &given.request);
}
