#include "systems/club/books/booktool/src/booktool_internal.h"

static const char *const object_names[] = {"account", "statement", "line", "text"};

static const char *const fixed_words[] = {
    NULL,
    NULL,
    "a date is outside its limits (the days of the statement, at most 400 days, value_date within 7 days)",
    "an amount is 0 or too large",
    "the account, statement or line is not known",
    NULL,
    NULL,
    NULL,
    "kind, currency and IBAN cannot change; add a new account instead",
    NULL,
    NULL,
    "the text store of the bank books is full",
    "a text part came out of order",
    "the text is already complete with other content",
};

static void put_bad_field(core_buf_t *text, const booktool_refusal_t *refusal) {
    booktool_put(text, "the ");
    booktool_put(text, object_names[refusal->object]);
    booktool_put(text, " is not valid (a field outside its limits)");
}

static void put_full(core_buf_t *text, const booktool_refusal_t *refusal) {
    if (refusal->object == BOOKTOOL_OBJECT_ACCOUNT) {
        booktool_put(text, "the list of accounts is full (16)");
    } else if (refusal->object == BOOKTOOL_OBJECT_STATEMENT) {
        booktool_put(text, "the list of statements is full (1024)");
    } else {
        booktool_put(text, "the list of bank lines is full (16384)");
    }
}

static void put_not_active(core_buf_t *text, const booktool_run_t *run, const booktool_refusal_t *refusal) {
    booktool_put_label(text, run->book, refusal->account);
    booktool_put(text, " was not active on ");
    booktool_put_date(text, refusal->day);
}

static void put_closed(core_buf_t *text, const booktool_refusal_t *refusal) {
    booktool_put_month(text, refusal->day);
    booktool_put(text, " is closed; reopen it first");
}

static void put_changed(core_buf_t *text, const booktool_refusal_t *refusal) {
    if (refusal->object != BOOKTOOL_OBJECT_STATEMENT) {
        booktool_put(text, "a line with this bank_ref is held with other content");
        return;
    }
    booktool_put(text, "statement ");
    core_buf_put_u64(text, refusal->subject);
    booktool_put(text, " differs; only file_id can be set");
}

static void put_has_lines(core_buf_t *text, const booktool_refusal_t *refusal) {
    booktool_put(text, "account ");
    core_buf_put_u64(text, refusal->account);
    booktool_put(text, " has lines or statements outside those days (first ");
    booktool_put_date(text, refusal->day);
    core_buf_put_char(text, ')');
}

static void put_voided(core_buf_t *text, const booktool_refusal_t *refusal) {
    booktool_put(text, "statement ");
    core_buf_put_u64(text, refusal->subject);
    booktool_put(text, refusal->object == BOOKTOOL_OBJECT_LINE ? " is voided" : " is already voided");
}

static bool put_dated(core_buf_t *text, const booktool_run_t *run, const booktool_refusal_t *refusal) {
    switch (refusal->reason) {
    case BANKBOOK_REJECT_NOT_ACTIVE: put_not_active(text, run, refusal); return true;
    case BANKBOOK_REJECT_CLOSED: put_closed(text, refusal); return true;
    case BANKBOOK_REJECT_HAS_LINES: put_has_lines(text, refusal); return true;
    default: return false;
    }
}

static bool put_shaped(core_buf_t *text, const booktool_refusal_t *refusal) {
    switch (refusal->reason) {
    case BANKBOOK_REJECT_BAD_FIELD: put_bad_field(text, refusal); return true;
    case BANKBOOK_REJECT_CHANGED: put_changed(text, refusal); return true;
    case BANKBOOK_REJECT_FULL: put_full(text, refusal); return true;
    case BANKBOOK_REJECT_VOIDED: put_voided(text, refusal); return true;
    default: return false;
    }
}

void booktool_put_words(core_buf_t *text, const booktool_run_t *run, const booktool_refusal_t *refusal) {
    uint8_t reason = refusal->reason;
    if (put_dated(text, run, refusal) || put_shaped(text, refusal)) return;
    if (reason < sizeof fixed_words / sizeof fixed_words[0] && fixed_words[reason] != NULL) {
        booktool_put(text, fixed_words[reason]);
        return;
    }
    booktool_put(text, "the change is not valid (reason ");
    core_buf_put_u64(text, reason);
    core_buf_put_char(text, ')');
}

static bool holds_semicolon(core_str_t written, size_t from) {
    size_t position;
    for (position = from; position < written.len; position++) {
        if (written.ptr[position] == ';') return true;
    }
    return false;
}

bool booktool_close_refusal(core_buf_t *text, size_t start) {
    if (holds_semicolon(core_buf_str(text), start)) return booktool_fail(text, ". Nothing changed.");
    return booktool_fail(text, "; nothing changed.");
}

bool booktool_refuse(core_buf_t *text, const booktool_run_t *run, const booktool_refusal_t *refusal) {
    size_t start;
    booktool_put(text, "Refused: ");
    start = core_buf_len(text);
    booktool_put_words(text, run, refusal);
    return booktool_close_refusal(text, start);
}

bool booktool_refuse_with(core_buf_t *text, const char *words) {
    size_t start;
    booktool_put(text, "Refused: ");
    start = core_buf_len(text);
    booktool_put(text, words);
    return booktool_close_refusal(text, start);
}

bool booktool_not_recorded(core_buf_t *text, const char *done) {
    booktool_put(text, "Not ");
    booktool_put(text, done);
    return booktool_fail(text, ": the change could not be recorded.");
}
