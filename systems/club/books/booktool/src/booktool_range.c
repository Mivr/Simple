#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_match.h"

static const char *const source_words[] = {"bank", "cash"};

static const char *const show_words[] = {"unmatched", "matched", "all"};

bool booktool_matching(const booktool_run_t *run, core_buf_t *text) {
    if (run->recon != NULL) return true;
    return booktool_fail(text, "matching is not available yet.");
}

booktool_arg_t booktool_arg_choice(const json_value_t *args, const char *name, const char *const *words,
                                   size_t n_words, uint8_t *chosen) {
    const json_value_t *given = booktool_arg(args, name);
    core_str_t word;
    size_t position;
    if (given == NULL) return BOOKTOOL_ARG_ABSENT;
    if (!json_get_str(given, &word)) return BOOKTOOL_ARG_BAD;
    for (position = 0; position < n_words; position++) {
        if (!core_str_eq(word, core_str_from_cstr(words[position]))) continue;
        *chosen = (uint8_t)position;
        return BOOKTOOL_ARG_GIVEN;
    }
    return BOOKTOOL_ARG_BAD;
}

bool booktool_put_bad_choice(core_buf_t *text, const char *message) {
    return booktool_fail(text, message);
}

int32_t booktool_previous_month(const booktool_run_t *run) {
    return eutime_month_first(eutime_month_first(run->today) - 1);
}

static bool read_offset(const json_value_t *args, uint32_t *offset, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "offset");
    if (given == NULL || booktool_whole_number(given, 0, BOOKTOOL_OFFSET_MAX, offset)) return true;
    booktool_put_bad_whole(text, "offset", 0, BOOKTOOL_OFFSET_MAX);
    return false;
}

static bool read_given(const booktool_run_t *run, const json_value_t *args, booktool_range_t *range,
                       core_buf_t *text) {
    if (booktool_arg_month(args, &range->month, text) == BOOKTOOL_ARG_BAD) return false;
    if (booktool_arg_day(args, "from_date", "from_date", &range->from_day, text) == BOOKTOOL_ARG_BAD) return false;
    if (booktool_arg_day(args, "to_date", "to_date", &range->to_day, text) == BOOKTOOL_ARG_BAD) return false;
    if (booktool_arg_account(run, args, &range->account, text) == BOOKTOOL_ARG_BAD) return false;
    if (booktool_arg_choice(args, "source", source_words, 2, &range->source) == BOOKTOOL_ARG_BAD) {
        return booktool_put_bad_choice(text, "source: give bank or cash.");
    }
    if (booktool_arg_choice(args, "status", show_words, 3, &range->show) == BOOKTOOL_ARG_BAD) {
        return booktool_put_bad_choice(text, "status: give unmatched, matched or all.");
    }
    return read_offset(args, &range->offset, text);
}

static bool combine(const json_value_t *args, booktool_range_t *range, core_buf_t *text) {
    bool has_from = booktool_arg(args, "from_date") != NULL, has_to = booktool_arg(args, "to_date") != NULL;
    if (range->month != 0 && (has_from || has_to)) {
        return booktool_fail(text, "month: give either month or from_date and to_date.");
    }
    if (has_from && !has_to) return booktool_fail(text, "to_date: required with from_date.");
    if (has_to && !has_from) return booktool_fail(text, "from_date: required with to_date.");
    if (has_from && range->to_day < range->from_day) return booktool_fail(text, "to_date: must not be before from_date.");
    if (has_from && range->to_day - range->from_day >= BOOKTOOL_RANGE_DAYS) {
        return booktool_fail(text, "to_date: give at most 62 days from from_date.");
    }
    if (range->account != 0 && range->source == BOOKTOOL_FROM_CASH) {
        return booktool_fail(text, "account: not with source cash.");
    }
    return true;
}

bool booktool_read_range(const booktool_run_t *run, const json_value_t *args, booktool_range_t *range,
                         core_buf_t *text) {
    range->month = 0;
    range->from_day = 0;
    range->to_day = 0;
    range->account = 0;
    range->source = BOOKTOOL_FROM_BANK;
    range->show = BOOKTOOL_SHOW_UNMATCHED;
    range->offset = 0;
    if (!read_given(run, args, range, text) || !combine(args, range, text)) return false;
    if (range->from_day != 0) return true;
    if (range->month == 0) range->month = booktool_previous_month(run);
    range->from_day = range->month;
    range->to_day = eutime_month_next(range->month) - 1;
    return true;
}

void booktool_put_range(core_buf_t *text, const booktool_range_t *range) {
    if (range->month != 0) {
        booktool_put_month(text, range->month);
        return;
    }
    booktool_put_date(text, range->from_day);
    booktool_put(text, " to ");
    booktool_put_date(text, range->to_day);
}

void booktool_put_of_label(core_buf_t *text, const booktool_run_t *run, uint8_t account) {
    if (account == 0) return;
    booktool_put(text, " of ");
    booktool_put_label(text, run->book, account);
}

bool booktool_cut(core_buf_t *text, size_t mark) {
    if (core_buf_len(text) <= BOOKTOOL_TEXT_BUDGET - BOOKTOOL_NOT_SHOWN_RESERVE) return false;
    core_buf_truncate(text, mark);
    return true;
}

void booktool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset) {
    core_buf_put_u64(text, not_shown);
    booktool_put(text, " more not shown; call again with offset ");
    core_buf_put_u64(text, next_offset);
    booktool_put_line(text, ".");
}

static bool later(int32_t night, uint32_t entry, const booktool_cash_at_t *than) {
    return night > than->night || (night == than->night && entry > than->entry);
}

bool booktool_next_cash(const booktool_run_t *run, int32_t from_day, int32_t to_day, booktool_cash_at_t *at) {
    booktool_cash_at_t best = {0, 0};
    uint32_t entry, count = run->ledger == NULL ? 0 : run->ledger->n_entries;
    for (entry = 1; entry <= count && entry <= LEDGER_ENTRIES_CAP; entry++) {
        const ledger_record_t *record = ledger_entry(run->ledger, entry);
        if (record == NULL || record->night < from_day || record->night > to_day) continue;
        if (!later(record->night, entry, at)) continue;
        if (best.entry == 0 || !later(record->night, entry, &best)) {
            best.night = record->night;
            best.entry = entry;
        }
    }
    if (best.entry == 0) return false;
    *at = best;
    return true;
}
