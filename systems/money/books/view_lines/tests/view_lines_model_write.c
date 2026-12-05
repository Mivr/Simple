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
    if (object == 0u) model_put("the list of accounts is full (16)");
    else if (object == 1u) model_put("the list of statements is full (1024)");
    else model_put("the list of bank lines is full (16384)");
}

static void changed_words(const model_words *words) {
    if (words->object != 1u) {
        model_put("a line with this bank_ref is held with other content");
        return;
    }
    model_put("statement ");
    model_u64(words->subject);
    model_put(" differs; only file_id can be set");
}

void model_words_put(const bankbook_book *book, const model_words *words) {
    const char *fixed = fixed_words(words->reason);
    if (words->reason == 5) {
        model_account_label(book, words->account);
        model_put(" was not active on ");
        model_date(words->day);
    } else if (words->reason == 6) {
        model_month(words->day);
        model_put(" is closed; reopen it first");
    } else if (words->reason == 9) {
        model_put("account ");
        model_u64(words->account);
        model_put(" has lines or statements outside those days (first ");
        model_date(words->day);
        model_put(")");
    } else if (words->reason == 1) {
        model_put("the ");
        model_put(objects[words->object & 3u]);
        model_put(" is not valid (a field outside its limits)");
    } else if (words->reason == 7) {
        changed_words(words);
    } else if (words->reason == 10) {
        full_words(words->object);
    } else if (words->reason == 14) {
        model_put("statement ");
        model_u64(words->subject);
        model_put(words->object == 2u ? " is voided" : " is already voided");
    } else if (fixed != NULL) {
        model_put(fixed);
    } else {
        model_put("the change is not valid (reason ");
        model_u64(words->reason);
        model_put(")");
    }
}

bool model_words_hold_semicolon(const bankbook_book *book, const model_words *words) {
    size_t before = model_length();
    bool found;
    model_words_put(book, words);
    found = memchr(model_chars() + before, ';', model_length() - before) != NULL;
    model_truncate(before);
    return found;
}

static void refused(const bankbook_book *book, const model_words *words) {
    model_put("Refused: ");
    model_words_put(book, words);
    model_put(model_words_hold_semicolon(book, words) ? ". Nothing changed.\n" : "; nothing changed.\n");
}

static void special(const char *words) {
    model_put("Refused: ");
    model_put(words);
    model_put("; nothing changed.\n");
}

bool model_write_failed(const model_state *state, const books_answered *answered) {
    const bankbook_book *book = state->book;
    bool statement_held = answered->subject != 0u && answered->subject <= book->n_statements && answered->subject <= BOOKS_STATEMENTS_MAX;
    bool account_held = answered->account != 0u && answered->account <= book->n_accounts && answered->account <= BOOKS_ACCOUNTS_MAX;
    if (answered->call.ticket.tool == 1u) {
        if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) return false;
        return answered->outcome == BOOKS_OUTCOME_REFUSED || !account_held;
    }
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) return true;
    if (answered->outcome == BOOKS_OUTCOME_DONE) return !statement_held;
    return answered->added == 0u ? !statement_held : answered->subject == 0u;
}

static void account_refusal(const model_state *state, const books_answered *answered, const unsigned char *tail,
                            uint32_t tail_bytes) {
    model_words words = {.object = 0, .reason = answered->reason, .account = answered->account, .subject = answered->subject,
                         .day = answered->from_day};
    if (answered->refusal == 1u) {
        model_put("Refused: ");
        model_put_bytes(tail, tail_bytes);
        model_put(" is already used by account ");
        model_u64(answered->subject);
        model_put("; nothing changed.\n");
    } else if (answered->reason == 2) {
        special("closed_date is before opened_date");
    } else if (answered->reason == 4) {
        model_put("Refused: account ");
        model_u64(answered->account);
        model_put(" is not known; nothing changed.\n");
    } else {
        refused(state->book, &words);
    }
}

void model_set_account(const model_state *state, const books_answered *answered, const unsigned char *tail,
                       uint32_t tail_bytes) {
    const bankbook_book *book = state->book;
    bool adding = answered->added != 0u;
    bool held = answered->account != 0u && answered->account <= book->n_accounts && answered->account <= BOOKS_ACCOUNTS_MAX;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        account_refusal(state, answered, tail, tail_bytes);
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        model_put("Unchanged.\n");
        model_account_line(book, answered->account);
    } else if (!held) {
        model_put(adding ? "Not added: the change could not be recorded.\n" : "Not changed: the change could not be recorded.\n");
    } else {
        model_put(adding ? "Added account " : "Changed account ");
        model_u64(book->accounts[answered->account - 1u].account);
        if (adding) {
            model_put(" ");
            model_account_label(book, answered->account);
        }
        model_put(".\n");
        model_account_line(book, answered->account);
    }
}

static void recorded(const bankbook_book *book, const books_bankbook_statement_set *held) {
    uint16_t currency = model_currency(book, held->account);
    model_put("Recorded statement ");
    model_u64(held->statement);
    model_put(" of ");
    model_account_label(book, held->account);
    model_put(", ");
    model_date(held->from_day);
    model_put(" to ");
    model_date(held->to_day);
    model_put(": ");
    model_count(held->n_lines, "line", "lines");
    model_put(" expected, ");
    model_money(held->opening_cents, currency);
    model_put(" to ");
    model_money(held->closing_cents, currency);
    model_put(".\n");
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
    bool in_book = answered->subject != 0u && answered->subject <= book->n_statements && answered->subject <= BOOKS_STATEMENTS_MAX;
    const books_bankbook_statement_set *held = in_book ? &book->statements[answered->subject - 1u] : NULL;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        statement_refusal(state, answered);
    } else if (model_write_failed(state, answered)) {
        model_put("Not recorded: the change could not be recorded.\n");
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED && answered->added == 0u) {
        model_put("Unchanged: statement ");
        model_u64(held->statement);
        model_put(" already has file ");
        model_u64(held->file);
        model_put(".\n");
    } else if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        model_put("Already recorded as statement ");
        model_u64(answered->subject);
        model_put(".\n");
    } else if (answered->added == 0u) {
        model_put("Attached file ");
        model_u64(held->file);
        model_put(" to statement ");
        model_u64(held->statement);
        model_put(".\n");
    } else {
        recorded(book, held);
    }
}
