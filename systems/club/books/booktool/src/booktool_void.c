#include <string.h>

#include "systems/club/books/booktool/src/booktool_match.h"

static const char *const void_words[] = {"duplicate", "wrong_import", "other"};

static const booktool_noun_t line_noun = {"line", "lines"};

typedef struct {
    uint32_t line;
    uint32_t statement;
    uint8_t reason;
} booktool_voiding_t;

static bool read_id(const json_value_t *args, const char *name, uint32_t max, uint32_t *id, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, name);
    if (given == NULL || booktool_whole_number(given, 1, max, id)) return true;
    booktool_put_bad_whole(text, name, 1, max);
    return false;
}

static bool read_reason(const json_value_t *args, booktool_voiding_t *voiding, core_buf_t *text) {
    switch (booktool_arg_choice(args, "void_reason", void_words, 3, &voiding->reason)) {
    case BOOKTOOL_ARG_ABSENT: return booktool_required("void_reason", text);
    case BOOKTOOL_ARG_BAD: return booktool_fail(text, "void_reason: give duplicate, wrong_import or other.");
    default: voiding->reason++; return true;
    }
}

static bool held(const booktool_run_t *run, const booktool_voiding_t *voiding, core_buf_t *text) {
    if (voiding->line != 0 && bankbook_line(run->book, voiding->line) == NULL) {
        booktool_put(text, "line_id: no line ");
        core_buf_put_u64(text, voiding->line);
        return booktool_fail(text, ".");
    }
    if (voiding->statement != 0 && bankbook_statement(run->book, (uint16_t)voiding->statement) == NULL) {
        booktool_put_no_statement(text, voiding->statement);
        return false;
    }
    return true;
}

static bool read_voiding(const booktool_run_t *run, const json_value_t *args, booktool_voiding_t *voiding,
                         core_buf_t *text) {
    static const char *const names[] = {"line_id", "statement_id", "void_reason"};
    memset(voiding, 0, sizeof *voiding);
    if (!booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    if (!read_id(args, "line_id", BANKBOOK_LINES_CAP, &voiding->line, text)) return false;
    if (!read_id(args, "statement_id", BANKBOOK_STATEMENTS_CAP, &voiding->statement, text)) return false;
    if (!read_reason(args, voiding, text)) return false;
    if ((voiding->line == 0) == (voiding->statement == 0)) {
        return booktool_fail(text, "give either line_id or statement_id.");
    }
    return held(run, voiding, text);
}

static uint32_t matched_line(const booktool_run_t *run, const booktool_voiding_t *voiding, uint32_t *match) {
    uint32_t line;
    *match = 0;
    if (run->recon == NULL) return 0;
    if (voiding->line != 0) {
        *match = booktool_first_match_of(run, RECON_LINE, voiding->line);
        return *match != 0 ? voiding->line : 0;
    }
    for (line = 1; line <= run->book->n_lines && line <= BANKBOOK_LINES_CAP; line++) {
        const bankbook_line_t *held_line = bankbook_line(run->book, line);
        if (held_line == NULL || held_line->statement != voiding->statement) continue;
        *match = booktool_first_match_of(run, RECON_LINE, line);
        if (*match != 0) return line;
    }
    return 0;
}

static bool already_voided(const booktool_run_t *run, const booktool_voiding_t *voiding) {
    const bankbook_statement_t *statement;
    if (voiding->line != 0) return bankbook_line(run->book, voiding->line)->void_reason != 0;
    statement = bankbook_statement(run->book, (uint16_t)voiding->statement);
    return statement->void_reason != 0;
}

static void put_what(core_buf_t *text, const booktool_voiding_t *voiding) {
    booktool_put(text, voiding->line != 0 ? "line " : "statement ");
    core_buf_put_u64(text, voiding->line != 0 ? voiding->line : voiding->statement);
}

static bool refused_before(core_buf_t *text, const booktool_run_t *run, const booktool_voiding_t *voiding) {
    uint32_t match = 0, line = matched_line(run, voiding, &match);
    if (line != 0) {
        booktool_put(text, "Refused: line ");
        core_buf_put_u64(text, line);
        booktool_put(text, " is in match ");
        core_buf_put_u64(text, match);
        return booktool_fail(text, "; dissolve it with unmatch first. Nothing changed.");
    }
    if (!already_voided(run, voiding)) return true;
    booktool_put(text, "Refused: ");
    put_what(text, voiding);
    return booktool_fail(text, " is already voided; nothing changed.");
}

static int32_t closed_day(const booktool_run_t *run, const booktool_voiding_t *voiding) {
    const bankbook_statement_t *statement;
    int32_t month;
    if (voiding->line != 0) return bankbook_line(run->book, voiding->line)->booked_day;
    statement = bankbook_statement(run->book, (uint16_t)voiding->statement);
    month = booktool_first_closed_month(run, statement->from_day, statement->to_day);
    return month != 0 ? month : statement->from_day;
}

static bool refused_after(core_buf_t *text, const booktool_run_t *run, const booktool_voiding_t *voiding,
                          uint8_t reason) {
    booktool_refusal_t refusal = {voiding->line != 0 ? BOOKTOOL_OBJECT_LINE : BOOKTOOL_OBJECT_STATEMENT, reason, 0,
                                  voiding->line != 0 ? voiding->line : voiding->statement, 0};
    if (reason == BANKBOOK_REJECT_CLOSED) refusal.day = closed_day(run, voiding);
    if (reason == BANKBOOK_REJECT_VOIDED) {
        booktool_put(text, "Refused: ");
        put_what(text, voiding);
        return booktool_fail(text, " is already voided; nothing changed.");
    }
    return booktool_refuse(text, run, &refusal);
}

static size_t lines_of(const booktool_run_t *run, uint32_t statement) {
    size_t count = 0;
    uint32_t line;
    for (line = 1; line <= run->book->n_lines && line <= BANKBOOK_LINES_CAP; line++) {
        const bankbook_line_t *held_line = bankbook_line(run->book, line);
        if (held_line != NULL && held_line->statement == statement) count++;
    }
    return count;
}

static void put_voided(core_buf_t *text, const booktool_run_t *run, const booktool_voiding_t *voiding) {
    const bankbook_statement_t *statement = bankbook_statement(run->book, (uint16_t)voiding->statement);
    booktool_put(text, "Voided ");
    put_what(text, voiding);
    if (voiding->line == 0 && statement != NULL) {
        booktool_put(text, " of ");
        booktool_put_label(text, run->book, statement->account);
        booktool_put(text, ", ");
        booktool_put_date(text, statement->from_day);
        booktool_put(text, " to ");
        booktool_put_date(text, statement->to_day);
        booktool_put(text, ", and its ");
        booktool_put_count(text, lines_of(run, voiding->statement), line_noun);
    }
    booktool_put(text, " (");
    booktool_put(text, void_words[voiding->reason - 1u]);
    booktool_put_line(text, ").");
    if (voiding->line != 0) booktool_put_bank_line(text, run, voiding->line);
}

bool booktool_void(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    booktool_voiding_t voiding;
    bankbook_void_t decision;
    booktool_result_t result;
    if (!read_voiding(run, args, &voiding, text) || !refused_before(text, run, &voiding)) return false;
    memset(&decision, 0, sizeof decision);
    decision.id = voiding.line != 0 ? voiding.line : voiding.statement;
    decision.what = voiding.line != 0 ? BANKBOOK_VOID_LINE : BANKBOOK_VOID_STATEMENT;
    decision.reason = voiding.reason;
    decision.person = run->ctx->env.call->person;
    decision.decided_utc = run->now_utc;
    result = booktool_submit(run->ctx, BANKBOOK_VOID, &decision, sizeof decision, BANKBOOK_VOIDED);
    if (result.outcome == BOOKTOOL_REFUSED) return refused_after(text, run, &voiding, result.reason);
    if (result.outcome != BOOKTOOL_ANSWERED) return booktool_not_recorded(text, "voided");
    put_voided(text, run, &voiding);
    return true;
}
