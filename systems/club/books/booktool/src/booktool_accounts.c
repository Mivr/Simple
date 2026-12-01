#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_internal.h"

static const char *const kind_words[] = {"", "bank", "payment institution", "acquirer wallet", "other"};

static const booktool_noun_t line_noun = {"line", "lines"};

typedef struct {
    const char *part;
    uint32_t used;
    uint32_t cap;
} booktool_space_part_t;

static void put_kind(core_buf_t *text, uint8_t kind) {
    if (kind != 0 && kind < sizeof kind_words / sizeof kind_words[0]) {
        booktool_put(text, kind_words[kind]);
        return;
    }
    booktool_put(text, "kind ");
    core_buf_put_u64(text, kind);
}

static const bankbook_statement_t *last_statement(const bankbook_slice_t *book, uint8_t account) {
    const bankbook_statement_t *last = NULL;
    uint32_t statement;
    for (statement = 1; statement <= book->n_statements && statement <= BANKBOOK_STATEMENTS_CAP; statement++) {
        const bankbook_statement_t *held = bankbook_statement(book, (uint16_t)statement);
        if (held == NULL || held->account != account || held->void_reason != 0) continue;
        if (last == NULL || held->to_day >= last->to_day) last = held;
    }
    return last;
}

static void put_last_balance(core_buf_t *text, const bankbook_slice_t *book, const bankbook_account_t *held) {
    const bankbook_statement_t *last = last_statement(book, held->account);
    if (last == NULL) {
        booktool_put(text, "no statement yet");
        return;
    }
    booktool_put(text, "last balance ");
    booktool_put_money(text, last->closing_cents, held->currency);
    booktool_put(text, " on ");
    booktool_put_date(text, last->to_day);
}

static void put_days(core_buf_t *text, const bankbook_account_t *held) {
    booktool_put(text, " | opened ");
    booktool_put_date(text, held->opened_day);
    if (held->closed_day == 0) return;
    booktool_put(text, " | closed ");
    booktool_put_date(text, held->closed_day);
}

void booktool_put_account_line(core_buf_t *text, const booktool_run_t *run, uint8_t account) {
    const bankbook_account_t *held = bankbook_account(run->book, account);
    if (held == NULL) return;
    booktool_put(text, "Account ");
    core_buf_put_u64(text, held->account);
    core_buf_put_char(text, ' ');
    core_buf_put(text, held->label, held->label_len);
    booktool_put(text, " | ");
    put_kind(text, held->kind);
    booktool_put(text, " | ");
    booktool_put_code(text, held->currency);
    if (held->iban_len > 0) {
        booktool_put(text, " | IBAN ");
        core_buf_put(text, held->iban, held->iban_len);
    }
    put_days(text, held);
    booktool_put(text, " | ");
    put_last_balance(text, run->book, held);
    core_buf_put_char(text, '\n');
}

static void put_incomplete(core_buf_t *text, const bankbook_slice_t *book, uint16_t statement, uint16_t currency) {
    const bankbook_statement_t *held = bankbook_statement(book, statement);
    uint32_t lines = 0;
    int64_t sum = 0;
    if (held == NULL || bankbook_statement_done(book, statement, &lines, &sum)) {
        booktool_put(text, "covered");
        return;
    }
    booktool_put(text, "statement ");
    core_buf_put_u64(text, statement);
    booktool_put(text, " incomplete (");
    core_buf_put_u64(text, lines);
    booktool_put(text, " of ");
    booktool_put_count(text, held->n_lines, line_noun);
    booktool_put(text, ", ");
    booktool_put_amount(text, sum);
    booktool_put(text, " of ");
    booktool_put_sum(text, held->closing_cents - held->opening_cents, currency);
    core_buf_put_char(text, ')');
}

static void put_dated_state(core_buf_t *text, const char *words, int32_t day) {
    booktool_put(text, words);
    booktool_put_date(text, day);
}

static void put_numbered_state(core_buf_t *text, uint16_t statement, const char *words) {
    booktool_put(text, "statement ");
    core_buf_put_u64(text, statement);
    booktool_put(text, words);
}

static void put_state(core_buf_t *text, const booktool_run_t *run, const bankbook_account_t *held, int32_t month) {
    bankbook_coverage_t cover;
    if (!bankbook_coverage(run->book, held->account, month, &cover)) {
        booktool_put(text, "not active");
    } else if (cover.first_gap_day != 0) {
        put_dated_state(text, "no statement from ", cover.first_gap_day);
    } else if (cover.balance_break_day != 0) {
        put_dated_state(text, "balance does not chain at ", cover.balance_break_day);
    } else if (cover.incomplete_statement != 0) {
        put_incomplete(text, run->book, cover.incomplete_statement, held->currency);
    } else if (cover.no_file_statement != 0) {
        put_numbered_state(text, cover.no_file_statement, " has no file");
    } else if (cover.closed_not_zero) {
        booktool_put(text, "closed with ");
        booktool_put_money(text, cover.closing_cents, held->currency);
        booktool_put(text, ", not 0.00");
    } else {
        booktool_put(text, "covered");
    }
}

static void put_months(core_buf_t *text, const booktool_run_t *run, uint8_t account, const int32_t *months,
                       size_t n_months) {
    const bankbook_account_t *held = bankbook_account(run->book, account);
    size_t position;
    if (held == NULL) return;
    for (position = 0; position < n_months; position++) {
        booktool_put(text, "  ");
        booktool_put_month(text, months[position]);
        booktool_put(text, ": ");
        put_state(text, run, held, months[position]);
        core_buf_put_char(text, '\n');
    }
}

static void put_warning(core_buf_t *text, const booktool_space_part_t *part) {
    uint64_t percent = part->cap == 0 ? 0 : (uint64_t)part->used * BOOKTOOL_PERCENT / part->cap;
    if (percent < BOOKTOOL_NEARLY_FULL_PERCENT) return;
    booktool_put(text, "Warning: the ");
    booktool_put(text, part->part);
    booktool_put(text, " of the bank books are ");
    core_buf_put_u64(text, percent);
    booktool_put(text, " % full (");
    core_buf_put_u64(text, part->used);
    booktool_put(text, " of ");
    core_buf_put_u64(text, part->cap);
    booktool_put_line(text, ").");
}

static void put_warnings(core_buf_t *text, const bankbook_slice_t *book) {
    bankbook_space_t space;
    booktool_space_part_t parts[4];
    size_t position;
    if (!bankbook_space(book, &space)) return;
    parts[0] = (booktool_space_part_t){"accounts", space.accounts_used, space.accounts_used + space.accounts_free};
    parts[1] = (booktool_space_part_t){"statements", space.statements_used,
                                       space.statements_used + space.statements_free};
    parts[2] = (booktool_space_part_t){"lines", space.lines_used, space.lines_used + space.lines_free};
    parts[3] = (booktool_space_part_t){"text store", space.pool_used, space.pool_used + space.pool_free};
    for (position = 0; position < sizeof parts / sizeof parts[0]; position++) put_warning(text, &parts[position]);
}

static size_t months_shown(const booktool_run_t *run, int32_t given, int32_t months[BOOKTOOL_MONTHS_SHOWN]) {
    size_t position;
    if (given != 0) {
        months[0] = given;
        return 1;
    }
    months[BOOKTOOL_MONTHS_SHOWN - 1] = eutime_month_first(run->today);
    for (position = BOOKTOOL_MONTHS_SHOWN - 1; position > 0; position--) {
        months[position - 1u] = eutime_month_first(months[position] - 1);
    }
    return BOOKTOOL_MONTHS_SHOWN;
}

bool booktool_list_accounts(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    static const char *const names[] = {"month"};
    int32_t given = 0, months[BOOKTOOL_MONTHS_SHOWN];
    size_t n_months, account;
    if (!booktool_args_object(args, text) || !booktool_args_known(args, "", names, 1, text)) return false;
    if (booktool_arg_month(args, &given, text) == BOOKTOOL_ARG_BAD) return false;
    n_months = months_shown(run, given, months);
    booktool_put(text, "Accounts: ");
    core_buf_put_u64(text, run->book->n_accounts);
    booktool_put_line(text, ".");
    if (run->book->n_accounts == 0) return true;
    for (account = 1; account <= run->book->n_accounts && account <= BANKBOOK_ACCOUNTS_CAP; account++) {
        booktool_put_account_line(text, run, (uint8_t)account);
        put_months(text, run, (uint8_t)account, months, n_months);
    }
    put_warnings(text, run->book);
    return true;
}
