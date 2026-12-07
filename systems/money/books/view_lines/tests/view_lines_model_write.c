#include <string.h>

#include "systems/money/books/view_lines/tests/view_lines_model.h"

static const char *const objects[] = {"account", "statement", "line", "text"};

static const char *fixed_words(uint8_t reason) {
    switch (reason) {
    case 2: return "a date is outside its limits (the days of the statement, at most 400 days, value_date within 7 days)";
    case 3: return "an amount is 0 or too large";
    case 4: return "the account, statement or line is not known";
    case 8: return "kind, currency and IBAN cannot change; add a new account instead";
    case 11: return "the text store of the bank books is full";
    case 12: return "a text part came out of order";
    case 13: return "the text is already complete with other content";
    default: return NULL;
    }
}

static void full_words(uint8_t object) {
    if (object == 0u) view_lines_model_put("the list of accounts is full (16)");
    else if (object == 1u) view_lines_model_put("the list of statements is full (1024)");
    else view_lines_model_put("the list of bank lines is full (16384)");
}

static void changed_words(const model_words *words) {
    if (words->object != 1u) {
        view_lines_model_put("a line with this bank_ref is held with other content");
        return;
    }
    view_lines_model_put("statement ");
    view_lines_model_u64(words->subject);
    view_lines_model_put(" differs; only file_id can be set");
}

static bool dated_words(const bankbook_book *book, const model_words *words) {
    if (words->reason == 5) {
        model_account_label(book, words->account);
        view_lines_model_put(" was not active on ");
        view_lines_model_date(words->day);
    } else if (words->reason == 6) {
        view_lines_model_month(words->day);
        view_lines_model_put(" is closed; reopen it first");
    } else if (words->reason == 9) {
        view_lines_model_put("account ");
        view_lines_model_u64(words->account);
        view_lines_model_put(" has lines or statements outside those days (first ");
        view_lines_model_date(words->day);
        view_lines_model_put(")");
    } else {
        return false;
    }
    return true;
}

static bool shaped_words(const model_words *words) {
    if (words->reason == 1) {
        view_lines_model_put("the ");
        view_lines_model_put(objects[words->object & 3u]);
        view_lines_model_put(" is not valid (a field outside its limits)");
    } else if (words->reason == 7) {
        changed_words(words);
    } else if (words->reason == 10) {
        full_words(words->object);
    } else if (words->reason == 14) {
        view_lines_model_put("statement ");
        view_lines_model_u64(words->subject);
        view_lines_model_put(words->object == 2u ? " is voided" : " is already voided");
    } else {
        return false;
    }
    return true;
}

void model_words_put(const bankbook_book *book, const model_words *words) {
    const char *fixed = fixed_words(words->reason);
    if (dated_words(book, words) || shaped_words(words)) return;
    if (fixed != NULL) {
        view_lines_model_put(fixed);
        return;
    }
    view_lines_model_put("the change is not valid (reason ");
    view_lines_model_u64(words->reason);
    view_lines_model_put(")");
}

bool model_words_hold_semicolon(const bankbook_book *book, const model_words *words) {
    size_t before = view_lines_model_length();
    bool found;
    model_words_put(book, words);
    found = memchr(model_chars() + before, ';', view_lines_model_length() - before) != NULL;
    view_lines_model_truncate(before);
    return found;
}

static void refused(const bankbook_book *book, const model_words *words) {
    view_lines_model_put("Refused: ");
    model_words_put(book, words);
    view_lines_model_put(model_words_hold_semicolon(book, words) ? ". Nothing changed.\n" : "; nothing changed.\n");
}

static void special(const char *words) {
    view_lines_model_put("Refused: ");
    view_lines_model_put(words);
    view_lines_model_put("; nothing changed.\n");
}

static bool statement_held(const bankbook_book *book, uint32_t statement) {
    return statement != 0u && statement <= book->n_statements && statement <= BOOKS_STATEMENTS_MAX;
}

static bool account_held(const bankbook_book *book, uint32_t account) {
    return account != 0u && account <= book->n_accounts && account <= BOOKS_ACCOUNTS_MAX;
}

bool model_write_failed(const model_state *state, const books_answered *answered) {
    bool held = statement_held(state->book, answered->subject);
    if (answered->call.ticket.tool == 1u) {
        if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) return false;
        return answered->outcome == BOOKS_OUTCOME_REFUSED || !account_held(state->book, answered->account);
    }
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) return true;
    if (answered->outcome == BOOKS_OUTCOME_DONE) return !held;
    return answered->added == 0u ? !held : answered->subject == 0u;
}

static void account_refusal(const model_state *state, const books_answered *answered, const unsigned char *tail,
                            uint32_t tail_bytes) {
    model_words words = {.object = 0, .reason = answered->reason, .account = answered->account, .subject = answered->subject,
                         .day = answered->from_day};
    if (answered->refusal == 1u) {
        view_lines_model_put("Refused: ");
        view_lines_model_put_bytes(tail, tail_bytes);
        view_lines_model_put(" is already used by account ");
        view_lines_model_u64(answered->subject);
        view_lines_model_put("; nothing changed.\n");
    } else if (answered->reason == 2) {
        special("closed_date is before opened_date");
    } else if (answered->reason == 4) {
        view_lines_model_put("Refused: account ");
        view_lines_model_u64(answered->account);
        view_lines_model_put(" is not known; nothing changed.\n");
    } else {
        refused(state->book, &words);
    }
}

void model_set_account(const model_state *state, const books_answered *answered, const unsigned char *tail,
                       uint32_t tail_bytes) {
    const bankbook_book *book = state->book;
    bool adding = answered->added != 0u;
    bool held = account_held(book, answered->account);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        account_refusal(state, answered, tail, tail_bytes);
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        view_lines_model_put("Unchanged.\n");
        model_account_line(book, answered->account);
    } else if (!held) {
        view_lines_model_put(adding ? "Not added: the change could not be recorded.\n" : "Not changed: the change could not be recorded.\n");
    } else {
        view_lines_model_put(adding ? "Added account " : "Changed account ");
        view_lines_model_u64(book->accounts[answered->account - 1u].account);
        if (adding) {
            view_lines_model_put(" ");
            model_account_label(book, answered->account);
        }
        view_lines_model_put(".\n");
        model_account_line(book, answered->account);
    }
}

static void recorded(const bankbook_book *book, const books_bankbook_statement_set *held) {
    uint16_t currency = model_currency(book, held->account);
    view_lines_model_put("Recorded statement ");
    view_lines_model_u64(held->statement);
    view_lines_model_put(" of ");
    model_account_label(book, held->account);
    view_lines_model_put(", ");
    view_lines_model_date(held->from_day);
    view_lines_model_put(" to ");
    view_lines_model_date(held->to_day);
    view_lines_model_put(": ");
    view_lines_model_count(held->n_lines, "line", "lines");
    view_lines_model_put(" expected, ");
    model_money(held->opening_cents, currency);
    view_lines_model_put(" to ");
    model_money(held->closing_cents, currency);
    view_lines_model_put(".\n");
}

static void statement_refusal(const model_state *state, const books_answered *answered) {
    model_words words = {.object = 1, .reason = answered->reason, .account = answered->account, .subject = answered->subject,
                         .day = answered->from_day};
    if (answered->reason == 2) special("the days are not valid (to_date before from_date, or more than 400 days)");
    else if (answered->reason == 3) special("a balance is above 100000000 in size");
    else if (answered->reason == 4) special("the account or statement is not known");
    else refused(state->book, &words);
}

void model_statement(const model_state *state, const books_answered *answered) {
    const bankbook_book *book = state->book;
    bool in_book = statement_held(book, answered->subject);
    const books_bankbook_statement_set *held = in_book ? &book->statements[answered->subject - 1u] : NULL;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        statement_refusal(state, answered);
    } else if (model_write_failed(state, answered)) {
        view_lines_model_put("Not recorded: the change could not be recorded.\n");
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED && answered->added == 0u) {
        view_lines_model_put("Unchanged: statement ");
        view_lines_model_u64(held->statement);
        view_lines_model_put(" already has file ");
        view_lines_model_u64(held->file);
        view_lines_model_put(".\n");
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        view_lines_model_put("Already recorded as statement ");
        view_lines_model_u64(answered->subject);
        view_lines_model_put(".\n");
    } else if (answered->added == 0u) {
        view_lines_model_put("Attached file ");
        view_lines_model_u64(held->file);
        view_lines_model_put(" to statement ");
        view_lines_model_u64(held->statement);
        view_lines_model_put(".\n");
    } else {
        recorded(book, held);
    }
}
