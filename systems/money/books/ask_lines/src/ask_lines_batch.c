#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

static const char *const ask_lines_line_names[] = {"booked_date", "amount", "bank_ref", "seq",  "value_date",
                                                   "balance_after", "kind", "subtype", "rows", "night",
                                                   "name",        "reference", "party_account"};

static void ask_lines_belongs(const ask_lines_run *run, const books_submit_lines *batch) {
    const books_bankbook_statement_set *held = bankbook_statement(run->books->book, batch->statement);
    if (args_failing(run->reader) || held == NULL || batch->account == 0u || held->account == batch->account) return;
    ask_lines_fail_number(run->reader, "account: statement ", batch->statement, " belongs to ");
    ask_lines_put_label(run->reader->text, run->books->book, held->account);
    core_buf_put_char(run->reader->text, '.');
}

static void ask_lines_batch_statement(const ask_lines_run *run, books_submit_lines *batch) {
    args_field field = {.name = "statement_id", .missing = "statement_id: required."};
    const json_value_t *value = NULL;
    (void)ask_lines_account(run, &batch->account);
    if (args_presence(run->reader, &field, &value) == ARGS_GIVEN) (void)ask_lines_statement(run, &batch->statement);
    ask_lines_belongs(run, batch);
}

static void ask_lines_batch_lines(const ask_lines_run *run, books_submit_lines *batch) {
    args_field field = {.name = "lines", .missing = "lines: required.", .wrong = "lines: give 1 to 50 lines."};
    args_keys keys;
    argpick_walk walk = {.least = 1, .most = BOOKS_SUBMIT_LINES_MAX};
    walk.keys = ask_lines_keys_of(ask_lines_line_names, sizeof ask_lines_line_names / sizeof ask_lines_line_names[0],
                                  &keys);
    while (argpick_records(run->reader, &field, &walk) == ARGS_GIVEN && walk.record != NULL) {
        ask_lines_read_line(run->reader, walk.record, walk.next - 1u, &run->scratch->lines[walk.next - 1u]);
    }
    batch->line_count = (uint8_t)walk.count;
}

void ask_lines_submit_lines(const ask_lines_run *run) {
    static const char *const names[] = {"account", "statement_id", "lines"};
    books_submit_lines batch;
    unsigned char *tail = NULL;
    uint32_t tail_bytes = 0;
    memset(&batch, 0, sizeof batch);
    batch.call = *run->call;
    ask_lines_known(run, names, sizeof names / sizeof names[0]);
    ask_lines_batch_statement(run, &batch);
    ask_lines_batch_lines(run, &batch);
    if (ask_lines_refused(run)) return;
    tail_bytes = (uint32_t)(batch.line_count * sizeof(books_line_put));
    tail = ask_lines_emit_books_submit_lines(run->out, &batch, tail_bytes);
    if (tail == NULL) return;
    memcpy(tail, run->scratch->lines, tail_bytes);
    ev_commit(run->out);
}
