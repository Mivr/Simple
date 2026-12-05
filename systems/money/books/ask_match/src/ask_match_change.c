#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argtext/argtext.h"
#include "systems/money/books/ask_match/src/ask_match_glue.h"

enum { ASK_MATCH_UNMATCH_KEYS = 2, ASK_MATCH_VOID_KEYS = 3, ASK_MATCH_VOID_WORDS = 3 };

static const char *const ask_match_unmatch_names[ASK_MATCH_UNMATCH_KEYS] = {"match_id", "why"};
static const char *const ask_match_void_names[ASK_MATCH_VOID_KEYS] = {"line_id", "statement_id", "void_reason"};
static const char *const ask_match_void_words[ASK_MATCH_VOID_WORDS] = {"duplicate", "wrong_import", "other"};

static const args_keys ask_match_void_reasons = {.names = ask_match_void_words, .count = ASK_MATCH_VOID_WORDS};

static const args_field ask_match_match_field = {.name = "match_id", .missing = "match_id: required.",
                                                 .wrong = "match_id: give a whole number from 1 to 16384.", .low = 1,
                                                 .high = BOOKS_MATCHES_MAX};
static const args_field ask_match_why_field = {.name = "why", .missing = "why: required.",
                                               .wrong = "why: give 1 to 160 bytes of text without line breaks.",
                                               .low = 1, .high = BOOKS_NOTE_MAX};
static const args_field ask_match_line_field = {.name = "line_id",
                                                .wrong = "line_id: give a whole number from 1 to 16384.", .low = 1,
                                                .high = BOOKS_LINES_MAX};
static const args_field ask_match_statement_field = {
    .name = "statement_id", .wrong = "statement_id: give a whole number from 1 to 1024.", .low = 1,
    .high = BOOKS_STATEMENTS_MAX};
static const args_field ask_match_void_reason_field = {.name = "void_reason", .missing = "void_reason: required.",
                                                       .wrong = "void_reason: give duplicate, wrong_import or other."};

static void ask_match_match_id(const ask_match_run *run, uint32_t *match) {
    uint64_t number = 0;
    if (args_u64(run->reader, &ask_match_match_field, &number) != ARGS_GIVEN) return;
    *match = (uint32_t)number;
    if (recon_match_of(run->reads->matches, *match) != NULL) return;
    ask_match_fail_number(run, "match_id: no match ", number, ".");
}

void ask_match_unmatch(const ask_match_run *run) {
    books_unmatch request;
    core_str_t why = {NULL, 0};
    memset(&request, 0, sizeof request);
    request.call = *run->call;
    if (ask_match_keys(run, ask_match_unmatch_names, ASK_MATCH_UNMATCH_KEYS)) {
        ask_match_match_id(run, &request.match);
        (void)argtext_printable(run->reader, &ask_match_why_field, &why);
    }
    if (ask_match_settled(run)) return;
    request.why_len = (uint16_t)why.len;
    ask_match_commit(run->out, ask_match_emit_books_unmatch(run->out, &request, (uint32_t)why.len), why.ptr,
                     (uint32_t)why.len);
}

static void ask_match_id(const ask_match_run *run, const args_field *field, uint32_t *target) {
    uint64_t number = 0;
    if (args_u64(run->reader, field, &number) == ARGS_GIVEN) *target = (uint32_t)number;
}

static void ask_match_void_reason(const ask_match_run *run, uint8_t *reason) {
    argpick_choice choice = {.words = &ask_match_void_reasons};
    if (argpick_exact_word(run->reader, &ask_match_void_reason_field, &choice) != ARGS_GIVEN) return;
    *reason = (uint8_t)(choice.choice + BOOKS_VOID_DUPLICATE);
}

static void ask_match_target(const ask_match_run *run, uint32_t line, uint32_t statement, books_void *request) {
    if (args_failing(run->reader)) return;
    if ((line == 0u) == (statement == 0u)) {
        args_fail(run->reader, "give either line_id or statement_id.");
        return;
    }
    request->what = line != 0u ? BOOKS_VOID_LINE : BOOKS_VOID_STATEMENT;
    request->target = line != 0u ? line : statement;
    if (line != 0u && bankbook_line_of(run->reads->book, line) == NULL) {
        ask_match_fail_number(run, "line_id: no line ", line, ".");
    } else if (statement != 0u && bankbook_statement(run->reads->book, statement) == NULL) {
        ask_match_fail_number(run, "statement_id: no statement ", statement, ".");
    }
}

void ask_match_void(const ask_match_run *run) {
    books_void request;
    uint32_t line = 0;
    uint32_t statement = 0;
    memset(&request, 0, sizeof request);
    request.call = *run->call;
    if (ask_match_keys(run, ask_match_void_names, ASK_MATCH_VOID_KEYS)) {
        ask_match_id(run, &ask_match_line_field, &line);
        ask_match_id(run, &ask_match_statement_field, &statement);
        ask_match_void_reason(run, &request.reason);
        ask_match_target(run, line, statement, &request);
    }
    if (ask_match_settled(run)) return;
    (void)ask_match_emit_books_void(run->out, &request);
}
