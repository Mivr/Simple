#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/ask_lines/tests/ask_lines_model.h"

enum {
    RANGE_MONTH = 0, RANGE_FROM, RANGE_TO, RANGE_ACCOUNT, RANGE_SOURCE, RANGE_STATUS, RANGE_OFFSET, RANGE_SLOTS
};
enum { SET_ACCOUNT = 0, SET_LABEL, SET_KIND, SET_CURRENCY, SET_IBAN, SET_OPENED, SET_CLOSED, SET_SLOTS };
enum {
    PUT_ACCOUNT = 0, PUT_STATEMENT, PUT_FROM, PUT_TO, PUT_OPENING, PUT_CLOSING, PUT_COUNT, PUT_MD5, PUT_FILE,
    PUT_ENTERED, PUT_SOURCE_FILE, PUT_SLOTS
};
enum { MODEL_RANGE_DAYS = 62, MODEL_STATEMENT_DAYS = 400, MODEL_ACCOUNTS = 2, MODEL_NIBBLE = 4, MODEL_LETTER = 10 };

typedef struct model_held {
    const char *label;
    const char *iban;
    uint8_t kind;
    uint16_t currency;
} model_held;

static const model_held held_accounts[MODEL_ACCOUNTS] = {
    {"pay-old", "LT123500010001234567", BOOKS_ACCOUNT_PAYMENT_INSTITUTION, 978},
    {"wallet-eur", "", BOOKS_ACCOUNT_ACQUIRER_WALLET, 978},
};

void ask_lines_model_accounts(model_run *run, model_expect *want) {
    const model_pick *month = run->call->top[RANGE_MONTH];
    books_answered answered = {.outcome = BOOKS_OUTCOME_READ};
    if (!model_walk(run, run->call->top, 0, 1)) {
        model_refused(run, want);
        return;
    }
    answered.month_given = ask_lines_model_given(month) ? 1u : 0u;
    answered.month_day = ask_lines_model_given(month) ? model_day(month->text) : model_day("2026-12-01");
    ask_lines_model_answer(run, want, &answered);
}

static void model_range_pair(model_run *run, bool has_from, bool has_to) {
    if (has_from && !has_to) ask_lines_model_fail(run, "to_date: required with from_date.");
    if (has_to && !has_from) ask_lines_model_fail(run, "from_date: required with to_date.");
}

static void model_range_days(model_run *run) {
    const model_pick *const *top = run->call->top;
    bool has_from = ask_lines_model_given(top[RANGE_FROM]), has_to = ask_lines_model_given(top[RANGE_TO]);
    int32_t from = model_day(top[RANGE_FROM]->text), until = model_day(top[RANGE_TO]->text);
    if (ask_lines_model_given(top[RANGE_MONTH]) && (has_from || has_to)) {
        ask_lines_model_fail(run, "month: give either month or from_date and to_date.");
    }
    model_range_pair(run, has_from, has_to);
    if (!has_from || !has_to) return;
    if (until < from) ask_lines_model_fail(run, "to_date: must not be before from_date.");
    if (until - from >= MODEL_RANGE_DAYS) ask_lines_model_fail(run, "to_date: give at most 62 days from from_date.");
}

static void model_range_window(const model_pick *const *top, books_answered *answered) {
    if (ask_lines_model_given(top[RANGE_FROM])) {
        answered->from_day = model_day(top[RANGE_FROM]->text);
        answered->to_day = model_day(top[RANGE_TO]->text);
        return;
    }
    answered->month_given = ask_lines_model_given(top[RANGE_MONTH]) ? 1u : 0u;
    answered->month_day = model_day(answered->month_given != 0u ? top[RANGE_MONTH]->text : "2026-11-01");
    answered->from_day = answered->month_day;
    answered->to_day = eutime_month_next(answered->month_day) - 1;
}

void ask_lines_model_range(model_run *run, model_expect *want) {
    const model_pick *const *top = run->call->top;
    books_answered answered = {.outcome = BOOKS_OUTCOME_READ};
    if (model_walk(run, top, 0, RANGE_SLOTS)) model_range_days(run);
    if (top[RANGE_ACCOUNT]->number != 0 && top[RANGE_SOURCE]->number == BOOKS_FROM_CASH) {
        ask_lines_model_fail(run, "account: not with source cash.");
    }
    if (run->failed) {
        model_refused(run, want);
        return;
    }
    model_range_window(top, &answered);
    answered.account = (uint8_t)top[RANGE_ACCOUNT]->number;
    answered.source = (uint8_t)top[RANGE_SOURCE]->number;
    answered.status = (uint8_t)top[RANGE_STATUS]->number;
    answered.offset = (uint32_t)top[RANGE_OFFSET]->number;
    ask_lines_model_answer(run, want, &answered);
}

static uint8_t model_given_bits(const model_pick *const *top) {
    uint8_t given = 0;
    if (ask_lines_model_given(top[SET_LABEL])) given |= BOOKS_ACCOUNT_GIVEN_LABEL;
    if (ask_lines_model_given(top[SET_OPENED])) given |= BOOKS_ACCOUNT_GIVEN_OPENED;
    if (ask_lines_model_given(top[SET_CLOSED])) given |= BOOKS_ACCOUNT_GIVEN_CLOSED;
    return given;
}

static void model_set_ready(model_run *run) {
    const model_pick *const *top = run->call->top;
    if (top[SET_ACCOUNT]->number != 0) {
        if (model_given_bits(top) == 0u) ask_lines_model_fail(run, "account: give label, opened_date or closed_date to change.");
        return;
    }
    if (!ask_lines_model_given(top[SET_LABEL])) ask_lines_model_fail(run, "label: required.");
    if (top[SET_KIND]->number == 0) ask_lines_model_fail(run, "kind: required.");
    if (top[SET_CURRENCY]->number == 0) ask_lines_model_fail(run, "currency: required.");
    if (!ask_lines_model_given(top[SET_OPENED])) ask_lines_model_fail(run, "opened_date: required.");
}

static bool model_fixed_differ(const model_pick *const *top) {
    const model_held *held = &held_accounts[top[SET_ACCOUNT]->number - 1];
    if (top[SET_KIND]->number != 0 && top[SET_KIND]->number != held->kind) return true;
    if (top[SET_CURRENCY]->number != 0 && top[SET_CURRENCY]->number != held->currency) return true;
    return ask_lines_model_given(top[SET_IBAN]) && strcmp(top[SET_IBAN]->text, held->iban) != 0;
}

static uint8_t model_owner(const char *label) {
    for (uint8_t account = 0; account < MODEL_ACCOUNTS; account++) {
        if (strcmp(label, held_accounts[account].label) == 0) return (uint8_t)(account + 1u);
    }
    return 0;
}

static bool model_set_refused(model_run *run, model_expect *want) {
    const model_pick *const *top = run->call->top;
    uint8_t account = (uint8_t)top[SET_ACCOUNT]->number;
    const char *label = ask_lines_model_given(top[SET_LABEL]) ? top[SET_LABEL]->text : held_accounts[account - 1u].label;
    books_answered answered = {.outcome = BOOKS_OUTCOME_REFUSED, .account = account, .added = account == 0u ? 1u : 0u};
    if (account != 0u && model_fixed_differ(top)) {
        answered.reason = BOOKS_BANKBOOK_REJECT_FIXED;
        answered.subject = account;
        ask_lines_model_answer(run, want, &answered);
        return true;
    }
    answered.subject = model_owner(label);
    if (answered.subject == 0u || answered.subject == account) return false;
    answered.refusal = 1;
    (void)snprintf(run->text, sizeof run->text, "%s", label);
    ask_lines_model_answer(run, want, &answered);
    return true;
}

static void model_text_into(char *room, uint8_t *length, const char *text) {
    *length = (uint8_t)strlen(text);
    memcpy(room, text, *length);
}

static void model_set_request(const model_run *run, model_expect *want) {
    const model_pick *const *top = run->call->top;
    books_set_account request;
    memset(&request, 0, sizeof request);
    request.call = *run->prefix;
    request.account = (uint8_t)top[SET_ACCOUNT]->number;
    request.given = model_given_bits(top);
    if (ask_lines_model_given(top[SET_LABEL])) model_text_into(request.label, &request.label_len, top[SET_LABEL]->text);
    request.opened_day = model_day(top[SET_OPENED]->text);
    request.closed_day = model_day(top[SET_CLOSED]->text);
    if (request.account == 0u) {
        request.kind = (uint8_t)top[SET_KIND]->number;
        request.currency = (uint16_t)top[SET_CURRENCY]->number;
        if (ask_lines_model_given(top[SET_IBAN])) model_text_into(request.iban, &request.iban_len, top[SET_IBAN]->text);
    }
    ask_lines_model_put(want, BOOKS_SET_ACCOUNT, &request, sizeof request);
}

void ask_lines_model_set_account(model_run *run, model_expect *want) {
    if (model_walk(run, run->call->top, 0, SET_SLOTS)) model_set_ready(run);
    if (run->failed) {
        model_refused(run, want);
        return;
    }
    if (model_set_refused(run, want)) return;
    model_set_request(run, want);
}

static bool model_has(const model_run *run, uint8_t slot) {
    return ask_lines_model_given(run->call->top[slot]);
}

static void model_only_file(model_run *run) {
    const model_pick *const *top = run->call->top;
    bool more = false;
    if (top[PUT_FILE]->number == 0) ask_lines_model_fail(run, "file_id: required.");
    for (uint8_t slot = PUT_FROM; slot <= PUT_MD5; slot++) more = more || model_has(run, slot);
    if (more || top[PUT_ENTERED]->number != 0 || top[PUT_SOURCE_FILE]->number != 0) {
        ask_lines_model_fail(run, "statement_id: give only account and file_id with statement_id.");
    }
}

static uint8_t model_entered(const model_run *run) {
    int64_t entered = run->call->top[PUT_ENTERED]->number;
    if (entered != 0) return (uint8_t)entered;
    return model_has(run, PUT_MD5) ? BOOKS_STATEMENT_FILE : BOOKS_STATEMENT_TYPED;
}

static void model_range_ready(model_run *run) {
    static const char *const needed[] = {"from_date: required.", "to_date: required.", "opening: required.",
                                         "closing: required.", "line_count: required."};
    const model_pick *const *top = run->call->top;
    int32_t from = model_day(top[PUT_FROM]->text), until = model_day(top[PUT_TO]->text);
    for (uint8_t slot = PUT_FROM; slot <= PUT_COUNT; slot++) {
        if (!model_has(run, slot)) ask_lines_model_fail(run, needed[slot - PUT_FROM]);
    }
    if (run->failed) return;
    if (until < from) ask_lines_model_fail(run, "to_date: must not be before from_date.");
    if (until - from >= MODEL_STATEMENT_DAYS) ask_lines_model_fail(run, "to_date: give at most 400 days from from_date.");
    if (model_entered(run) == BOOKS_STATEMENT_FILE && !model_has(run, PUT_MD5)) {
        ask_lines_model_fail(run, "md5: required with entered file.");
    }
    if (model_entered(run) == BOOKS_STATEMENT_TYPED && model_has(run, PUT_MD5)) ask_lines_model_fail(run, "md5: not with entered typed.");
}

static uint8_t model_nibble(char digit) {
    if (digit >= '0' && digit <= '9') return (uint8_t)(digit - '0');
    if (digit >= 'a' && digit <= 'f') return (uint8_t)(digit - 'a' + MODEL_LETTER);
    return (uint8_t)(digit - 'A' + MODEL_LETTER);
}

void model_hex(const char *hex, uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        bytes[place] = (uint8_t)((model_nibble(hex[2u * place]) << MODEL_NIBBLE) | model_nibble(hex[2u * place + 1u]));
    }
}

static void model_statement_request(const model_run *run, model_expect *want) {
    const model_pick *const *top = run->call->top;
    books_submit_statement request;
    memset(&request, 0, sizeof request);
    request.call = *run->prefix;
    request.statement = (uint16_t)top[PUT_STATEMENT]->number;
    request.account = (uint8_t)top[PUT_ACCOUNT]->number;
    request.from_day = model_day(top[PUT_FROM]->text);
    request.to_day = model_day(top[PUT_TO]->text);
    request.opening_cents = top[PUT_OPENING]->number;
    request.closing_cents = top[PUT_CLOSING]->number;
    request.n_lines = (uint32_t)top[PUT_COUNT]->number;
    if (model_has(run, PUT_MD5)) model_hex(top[PUT_MD5]->text, request.checksum, BOOKS_CHECKSUM_BYTES);
    request.file = (uint32_t)top[PUT_FILE]->number;
    request.source = request.statement == 0u ? model_entered(run) : 0u;
    request.source_file = top[PUT_SOURCE_FILE]->number == top[PUT_FILE]->number ? 0u : (uint32_t)top[PUT_SOURCE_FILE]->number;
    ask_lines_model_put(want, BOOKS_SUBMIT_STATEMENT, &request, sizeof request);
}

void ask_lines_model_statement(model_run *run, model_expect *want) {
    const model_pick *const *top = run->call->top;
    if (model_walk(run, top, 0, PUT_FROM) && top[PUT_STATEMENT]->number == 1 && top[PUT_ACCOUNT]->number != 1) {
        ask_lines_model_fail(run, "statement_id: no statement 1.");
    }
    if (model_walk(run, top, PUT_FROM, PUT_SLOTS) && top[PUT_STATEMENT]->number != 0) model_only_file(run);
    if (!run->failed && top[PUT_STATEMENT]->number == 0) model_range_ready(run);
    if (run->failed) {
        model_refused(run, want);
        return;
    }
    model_statement_request(run, want);
}
