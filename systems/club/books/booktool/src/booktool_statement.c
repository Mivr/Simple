#include <string.h>

#include "systems/club/books/booktool/src/booktool_statement.h"

static const booktool_noun_t line_noun = {"line", "lines"};

static bankbook_statement_t command_of(const booktool_run_t *run, const booktool_statement_args_t *given) {
    bankbook_statement_t command;
    if (given->statement != 0) {
        command = *bankbook_statement(run->book, given->statement);
        command.file = given->file;
        return command;
    }
    memset(&command, 0, sizeof command);
    command.account = given->account;
    command.source = given->entered;
    command.from_day = given->from_day;
    command.to_day = given->to_day;
    command.file = given->file;
    command.opening_cents = given->opening_cents;
    command.closing_cents = given->closing_cents;
    command.n_lines = given->line_count;
    command.source_file = given->source_file == given->file ? 0 : given->source_file;
    if (given->has_md5) memcpy(command.checksum, given->md5, sizeof command.checksum);
    return command;
}

static bool equal_statement(const bankbook_statement_t *held, const bankbook_statement_t *command) {
    return held->account == command->account && held->from_day == command->from_day &&
           held->to_day == command->to_day && held->opening_cents == command->opening_cents &&
           held->closing_cents == command->closing_cents && held->n_lines == command->n_lines &&
           memcmp(held->checksum, command->checksum, sizeof held->checksum) == 0;
}

static uint16_t equal_held(const bankbook_slice_t *book, const bankbook_statement_t *command) {
    uint32_t number;
    for (number = 1; number <= book->n_statements && number <= BANKBOOK_STATEMENTS_CAP; number++) {
        const bankbook_statement_t *held = bankbook_statement(book, (uint16_t)number);
        if (held != NULL && equal_statement(held, command)) return (uint16_t)number;
    }
    return 0;
}

static int32_t first_inactive(const booktool_run_t *run, const bankbook_statement_t *command) {
    if (!bankbook_active(run->book, command->account, command->from_day, command->from_day)) return command->from_day;
    if (!bankbook_active(run->book, command->account, command->to_day, command->to_day)) return command->to_day;
    return command->from_day;
}

static int32_t closed_month(const booktool_run_t *run, const bankbook_statement_t *command) {
    int32_t month = booktool_first_closed_month(run, command->from_day, command->to_day);
    return month != 0 ? month : command->from_day;
}

static bool refused(const booktool_run_t *run, const bankbook_statement_t *command, uint8_t reason,
                    core_buf_t *text) {
    booktool_refusal_t refusal = {BOOKTOOL_OBJECT_STATEMENT, reason, command->account, command->statement, 0};
    switch (reason) {
    case BANKBOOK_REJECT_BAD_DATE:
        return booktool_refuse_with(text, "the days are not valid (to_date before from_date, or more than 400 days)");
    case BANKBOOK_REJECT_BAD_AMOUNT: return booktool_refuse_with(text, "a balance is above 100000000 in size");
    case BANKBOOK_REJECT_UNKNOWN: return booktool_refuse_with(text, "the account or statement is not known");
    case BANKBOOK_REJECT_NOT_ACTIVE: refusal.day = first_inactive(run, command); break;
    case BANKBOOK_REJECT_CLOSED: refusal.day = closed_month(run, command); break;
    default: break;
    }
    return booktool_refuse(text, run, &refusal);
}

static void put_recorded(core_buf_t *text, const booktool_run_t *run, const bankbook_statement_t *fact) {
    const bankbook_account_t *account = bankbook_account(run->book, fact->account);
    uint16_t currency = account == NULL ? BOOKTOOL_CURRENCY_EUR : account->currency;
    booktool_put(text, "Recorded statement ");
    core_buf_put_u64(text, fact->statement);
    booktool_put(text, " of ");
    booktool_put_label(text, run->book, fact->account);
    booktool_put(text, ", ");
    booktool_put_date(text, fact->from_day);
    booktool_put(text, " to ");
    booktool_put_date(text, fact->to_day);
    booktool_put(text, ": ");
    booktool_put_count(text, fact->n_lines, line_noun);
    booktool_put(text, " expected, ");
    booktool_put_money(text, fact->opening_cents, currency);
    booktool_put(text, " to ");
    booktool_put_money(text, fact->closing_cents, currency);
    booktool_put_line(text, ".");
}

static void put_file_sentence(core_buf_t *text, const char *start, uint32_t first, const char *middle,
                              uint32_t second) {
    booktool_put(text, start);
    core_buf_put_u64(text, first);
    booktool_put(text, middle);
    core_buf_put_u64(text, second);
    booktool_put_line(text, ".");
}

static bool answered(const booktool_run_t *run, const booktool_result_t *result, bool attaching, core_buf_t *text) {
    bankbook_statement_t fact;
    if (!booktool_fact(run->ctx, result, BANKBOOK_STATEMENT_SET, &fact, sizeof fact)) {
        return booktool_not_recorded(text, "recorded");
    }
    if (attaching) {
        put_file_sentence(text, "Attached file ", fact.file, " to statement ", fact.statement);
    } else {
        put_recorded(text, run, &fact);
    }
    return true;
}

static bool nothing_made(const bankbook_statement_t *command, uint16_t equal, core_buf_t *text) {
    if (command->statement != 0) {
        put_file_sentence(text, "Unchanged: statement ", command->statement, " already has file ", command->file);
        return true;
    }
    if (equal == 0) return booktool_not_recorded(text, "recorded");
    booktool_put(text, "Already recorded as statement ");
    core_buf_put_u64(text, equal);
    booktool_put_line(text, ".");
    return true;
}

bool booktool_submit_statement(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    booktool_statement_args_t given;
    bankbook_statement_t command;
    booktool_result_t result;
    uint16_t equal;
    if (!booktool_statement_args(run, args, &given, text)) return false;
    command = command_of(run, &given);
    equal = command.statement == 0 ? equal_held(run->book, &command) : 0;
    result = booktool_submit(run->ctx, BANKBOOK_PUT_STATEMENT, &command, sizeof command, BANKBOOK_STATEMENT_SET);
    switch (result.outcome) {
    case BOOKTOOL_ANSWERED: return answered(run, &result, command.statement != 0, text);
    case BOOKTOOL_REFUSED: return refused(run, &command, result.reason, text);
    case BOOKTOOL_NO_FACT: return nothing_made(&command, equal, text);
    default: return booktool_not_recorded(text, "recorded");
    }
}
