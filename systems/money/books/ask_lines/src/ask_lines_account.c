#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

typedef struct ask_lines_currency_row {
    const char *code;
    uint16_t number;
} ask_lines_currency_row;

static const ask_lines_currency_row ask_lines_currencies[] = {
    {"EUR", 978}, {"BGN", 975}, {"USD", 840}, {"GBP", 826}, {"CHF", 756}, {"RON", 946}, {"PLN", 985},
    {"CZK", 203}, {"HUF", 348}, {"SEK", 752}, {"DKK", 208}, {"NOK", 578}, {"TRY", 949},
};

static const char *const ask_lines_kind_words[] = {"bank", "payment_institution", "acquirer_wallet", "other"};
static const args_keys ask_lines_kinds = {.names = ask_lines_kind_words, .count = 4};

static uint16_t ask_lines_currency_of(core_str_t code) {
    for (size_t index = 0; index < sizeof ask_lines_currencies / sizeof ask_lines_currencies[0]; index++) {
        if (core_str_eq(code, core_str_from_cstr(ask_lines_currencies[index].code))) {
            return ask_lines_currencies[index].number;
        }
    }
    return 0;
}

static void ask_lines_label(args_reader *reader, books_set_account *request) {
    args_field field = {.name = "label",
                        .wrong = "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter."};
    core_str_t label = {NULL, 0};
    if (argcode_account_label(reader, &field, &label) != ARGS_GIVEN) return;
    memcpy(request->label, label.ptr, label.len);
    request->label_len = (uint8_t)label.len;
    request->given |= BOOKS_ACCOUNT_GIVEN_LABEL;
}

static void ask_lines_kind_currency(args_reader *reader, books_set_account *request) {
    args_field kind = {.name = "kind", .wrong = "kind: give bank, payment_institution, acquirer_wallet or other."};
    args_field currency = {.name = "currency", .wrong = "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, "
                                                         "CZK, HUF, SEK, DKK, NOK, TRY."};
    argpick_choice choice = {.words = &ask_lines_kinds};
    core_str_t code = {NULL, 0};
    if (argpick_exact_word(reader, &kind, &choice) == ARGS_GIVEN) request->kind = (uint8_t)(choice.choice + 1u);
    if (argcode_currency(reader, &currency, &code) == ARGS_GIVEN) request->currency = ask_lines_currency_of(code);
}

static void ask_lines_iban(args_reader *reader, books_set_account *request) {
    args_field field = {.name = "iban", .wrong = "iban: give 15 to 34 letters and digits; spaces are removed.",
                        .low = BANKBOOK_IBAN_MIN, .high = BOOKS_IBAN_MAX};
    core_str_t iban = {NULL, 0};
    if (argcode_compact_account(reader, &field, &iban) != ARGS_GIVEN) return;
    memcpy(request->iban, iban.ptr, iban.len);
    request->iban_len = (uint8_t)iban.len;
}

static void ask_lines_account_days(args_reader *reader, books_set_account *request) {
    const json_value_t *closed = args_value(reader, "closed_date");
    core_str_t empty = {NULL, 0};
    if (ask_lines_day(reader, "", "opened_date", &request->opened_day) == ARGS_GIVEN) {
        request->given |= BOOKS_ACCOUNT_GIVEN_OPENED;
    }
    if (closed == NULL || args_failing(reader)) return;
    request->given |= BOOKS_ACCOUNT_GIVEN_CLOSED;
    if (json_get_str(closed, &empty) && empty.len == 0u) return;
    (void)ask_lines_day(reader, "", "closed_date", &request->closed_day);
}

static void ask_lines_add_ready(args_reader *reader, const books_set_account *request) {
    if ((request->given & BOOKS_ACCOUNT_GIVEN_LABEL) == 0u) args_fail(reader, "label: required.");
    if (request->kind == 0u) args_fail(reader, "kind: required.");
    if (request->currency == 0u) args_fail(reader, "currency: required.");
    if ((request->given & BOOKS_ACCOUNT_GIVEN_OPENED) == 0u) args_fail(reader, "opened_date: required.");
}

static bool ask_lines_fixed_differ(const books_bankbook_account_set *held, const books_set_account *request) {
    if (request->kind != 0u && request->kind != held->kind) return true;
    if (request->currency != 0u && request->currency != held->currency) return true;
    if (request->iban_len == 0u) return false;
    return request->iban_len != held->iban_len || memcmp(request->iban, held->iban, request->iban_len) != 0;
}

static void ask_lines_refuse(const ask_lines_run *run, const books_set_account *request, books_answered *answered,
                             core_str_t text) {
    answered->outcome = BOOKS_OUTCOME_REFUSED;
    answered->account = request->account;
    answered->added = (uint8_t)(request->account == 0u ? 1u : 0u);
    ask_lines_answer(run, answered, text);
}

static bool ask_lines_fixed_refused(const ask_lines_run *run, const books_set_account *request) {
    const books_bankbook_account_set *held = bankbook_account(run->books->book, request->account);
    books_answered answered = {.reason = BOOKS_BANKBOOK_REJECT_FIXED, .subject = request->account};
    if (held == NULL || !ask_lines_fixed_differ(held, request)) return false;
    ask_lines_refuse(run, request, &answered, (core_str_t){NULL, 0});
    return true;
}

static core_str_t ask_lines_label_of(const ask_lines_run *run, const books_set_account *request) {
    const books_bankbook_account_set *held = NULL;
    if ((request->given & BOOKS_ACCOUNT_GIVEN_LABEL) != 0u) return (core_str_t){request->label, request->label_len};
    held = bankbook_account(run->books->book, request->account);
    if (held == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){held->label, held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX};
}

static bool ask_lines_label_refused(const ask_lines_run *run, const books_set_account *request) {
    core_str_t label = ask_lines_label_of(run, request);
    uint8_t owner = bankbook_account_by_label(run->books->book, label);
    books_answered answered = {.refusal = ASK_LINES_REFUSAL_LABEL_TAKEN};
    if (owner == 0u || owner == request->account) return false;
    answered.subject = owner;
    ask_lines_refuse(run, request, &answered, label);
    return true;
}

static void ask_lines_change_ready(args_reader *reader, const books_set_account *request) {
    if ((request->given & BOOKS_ACCOUNT_GIVEN_ALL) != 0u) return;
    args_fail(reader, "account: give label, opened_date or closed_date to change.");
}

static void ask_lines_account_args(const ask_lines_run *run, books_set_account *request) {
    static const char *const names[] = {"account", "label", "kind", "currency", "iban", "opened_date", "closed_date"};
    ask_lines_known(run, names, sizeof names / sizeof names[0]);
    (void)ask_lines_account(run, &request->account);
    ask_lines_label(run->reader, request);
    ask_lines_kind_currency(run->reader, request);
    ask_lines_iban(run->reader, request);
    ask_lines_account_days(run->reader, request);
    if (request->account == 0u) ask_lines_add_ready(run->reader, request);
    if (request->account != 0u) ask_lines_change_ready(run->reader, request);
}

void ask_lines_set_account(const ask_lines_run *run) {
    books_set_account request;
    memset(&request, 0, sizeof request);
    request.call = *run->call;
    ask_lines_account_args(run, &request);
    if (ask_lines_refused(run)) return;
    if (request.account != 0u && ask_lines_fixed_refused(run, &request)) return;
    if (ask_lines_label_refused(run, &request)) return;
    if (request.account != 0u) {
        request.kind = 0;
        request.currency = 0;
        request.iban_len = 0;
        memset(request.iban, 0, sizeof request.iban);
    }
    (void)ask_lines_emit_books_set_account(run->out, &request);
}
