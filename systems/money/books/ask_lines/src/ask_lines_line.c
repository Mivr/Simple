#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

enum { ASK_LINES_PREFIX_BYTES = 24, ASK_LINES_UTF8_TOP = 0xC0, ASK_LINES_UTF8_FOLLOW = 0x80 };

typedef struct ask_lines_line_work {
    args_reader *reader;
    books_line_put *line;
    ask_lines_naming *naming;
    char prefix[ASK_LINES_PREFIX_BYTES];
    bool has_value_date;
    bool has_night;
    uint8_t reserved[2];
    int32_t value_day;
    int32_t night;
} ask_lines_line_work;

static const char ask_lines_from_one[] = ": give a whole number from 1 to 65535.";
static const char ask_lines_day_text[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
static const char ask_lines_kind_rest[] = ": give one of unknown, card_settlement, fee, transfer_in, transfer_out, "
                                          "own_transfer, payout, cash_deposit, cash_withdrawal, card_payment, tax, "
                                          "salary, interest, refund or other.";

_Static_assert(sizeof "lines[49].kind" - 1u + sizeof ask_lines_kind_rest <= ASK_LINES_FIELD_TEXT_BYTES,
               "the longest line text fits its room");
_Static_assert(sizeof "lines[49].booked_date: required." <= ASK_LINES_MISSING_TEXT_BYTES,
               "the longest required text fits its room");
_Static_assert(sizeof "lines[49]." <= ASK_LINES_PREFIX_BYTES, "the longest line prefix fits its room");

static void ask_lines_fail_field(const ask_lines_line_work *work, const char *name, const char *rest) {
    ask_lines_naming *naming = work->naming;
    ask_lines_name(naming, work->prefix, name, rest);
    args_fail(work->reader, naming->wrong);
}

static void ask_lines_short(const ask_lines_line_work *work, ask_lines_naming *naming, int64_t low, uint16_t *value) {
    uint64_t given = 0;
    naming->field.low = low;
    naming->field.high = ASK_LINES_SHORT_MAX;
    if (args_u64(work->reader, &naming->field, &given) == ARGS_GIVEN) *value = (uint16_t)given;
}

static void ask_lines_seq(const ask_lines_line_work *work) {
    ask_lines_naming *naming = work->naming;
    ask_lines_name(naming, work->prefix, "seq", ask_lines_from_one);
    ask_lines_need(naming, work->prefix, "seq");
    ask_lines_short(work, naming, 1, &work->line->seq);
}

static void ask_lines_counts(const ask_lines_line_work *work) {
    ask_lines_naming *naming = work->naming;
    ask_lines_name(naming, work->prefix, "subtype", ": give a whole number from 0 to 65535.");
    ask_lines_short(work, naming, 0, &work->line->subtype);
    ask_lines_name(naming, work->prefix, "rows", ask_lines_from_one);
    ask_lines_short(work, naming, 1, &work->line->rows);
}

static void ask_lines_booked(const ask_lines_line_work *work) {
    ask_lines_naming *naming = work->naming;
    ask_lines_name(naming, work->prefix, "booked_date", ask_lines_day_text);
    ask_lines_need(naming, work->prefix, "booked_date");
    (void)argday_day_2000(work->reader, &naming->field, &work->line->booked_day);
}

static void ask_lines_amount(const ask_lines_line_work *work) {
    static const char rest[] = ": give an amount with at most two decimals, not 0, at most 1000000 in size.";
    ask_lines_naming *naming = work->naming;
    ask_lines_name(naming, work->prefix, "amount", rest);
    ask_lines_need(naming, work->prefix, "amount");
    naming->field.low = -BOOKS_AMOUNT_MAX_CENTS;
    naming->field.high = BOOKS_AMOUNT_MAX_CENTS;
    if (argnum_cents_9(work->reader, &naming->field, &work->line->amount_cents) != ARGS_GIVEN) return;
    if (work->line->amount_cents == 0) args_fail(work->reader, naming->wrong);
}

static void ask_lines_bank_ref(const ask_lines_line_work *work) {
    static const char rest[] = ": give a UUID, 32 hex digits or a decimal id of up to 19 digits.";
    ask_lines_naming *naming = work->naming;
    core_str_t text = {NULL, 0};
    ask_lines_name(naming, work->prefix, "bank_ref", rest);
    ask_lines_need(naming, work->prefix, "bank_ref");
    if (argtext_bank_ref(work->reader, &naming->field, &text) == ARGS_GIVEN) ask_lines_ref_of(text, work->line->bank_ref);
}

static void ask_lines_kind(const ask_lines_line_work *work) {
    ask_lines_naming *naming = work->naming;
    core_str_t name = {NULL, 0};
    ask_lines_name(naming, work->prefix, "kind", ask_lines_kind_rest);
    if (args_string(work->reader, &naming->field, &name) != ARGS_GIVEN) return;
    if (!bankbook_kind_from_name(name, &work->line->kind)) args_fail(work->reader, naming->wrong);
}

static void ask_lines_required(const ask_lines_line_work *work) {
    ask_lines_booked(work);
    ask_lines_amount(work);
    ask_lines_bank_ref(work);
    ask_lines_seq(work);
}

static void ask_lines_optional(ask_lines_line_work *work) {
    work->has_value_date = args_value(work->reader, "value_date") != NULL;
    work->has_night = args_value(work->reader, "night") != NULL;
    (void)ask_lines_day(work->reader, work->prefix, "value_date", &work->value_day);
    if (ask_lines_balance(work->reader, work->prefix, "balance_after", &work->line->balance_cents) == ARGS_ABSENT) {
        work->line->balance_cents = BANKBOOK_NO_BALANCE;
    }
    ask_lines_kind(work);
    ask_lines_counts(work);
    (void)ask_lines_day(work->reader, work->prefix, "night", &work->night);
}

static uint8_t ask_lines_cut_text(core_str_t value, char *room) {
    size_t kept = value.len;
    if (kept > BOOKS_NAME_MAX) {
        kept = BOOKS_NAME_MAX;
        while (kept > 0u && ((unsigned char)value.ptr[kept] & ASK_LINES_UTF8_TOP) == ASK_LINES_UTF8_FOLLOW) kept--;
    }
    if (kept > 0u) memcpy(room, value.ptr, kept);
    return (uint8_t)kept;
}

static bool ask_lines_text(const ask_lines_line_work *work, const char *name, char *room, uint8_t *length) {
    ask_lines_naming *naming = work->naming;
    core_str_t value = {NULL, 0};
    ask_lines_name(naming, work->prefix, name, ": give text without control characters.");
    naming->field.high = INT64_MAX;
    if (argtext_printable(work->reader, &naming->field, &value) != ARGS_GIVEN) return false;
    *length = ask_lines_cut_text(value, room);
    return value.len > BOOKS_NAME_MAX;
}

static void ask_lines_party(const ask_lines_line_work *work) {
    ask_lines_naming *naming = work->naming;
    core_str_t value = {NULL, 0};
    ask_lines_name(naming, work->prefix, "party_account", ": give 1 to 34 letters and digits; spaces are removed.");
    naming->field.low = 1;
    naming->field.high = BOOKS_PARTY_ACCOUNT_MAX;
    if (argcode_compact_account(work->reader, &naming->field, &value) != ARGS_GIVEN) return;
    memcpy(work->line->party_account, value.ptr, value.len);
    work->line->party_account_len = (uint8_t)value.len;
}

static void ask_lines_texts(const ask_lines_line_work *work) {
    books_line_put *line = work->line;
    if (ask_lines_text(work, "name", line->name, &line->name_len)) line->flags |= BOOKS_LINE_NAME_CUT;
    if (ask_lines_text(work, "reference", line->reference, &line->reference_len)) line->flags |= BOOKS_LINE_REFERENCE_CUT;
    ask_lines_party(work);
}

static bool ask_lines_near(int32_t day, int32_t booked_day) {
    int32_t apart = day > booked_day ? day - booked_day : booked_day - day;
    return apart <= ASK_LINES_NEAR_DAYS;
}

static void ask_lines_days_fit(const ask_lines_line_work *work) {
    static const char too_far[] = ": give a day at most 7 days from booked_date.";
    const books_line_put *line = work->line;
    if (work->has_value_date && work->has_night) ask_lines_fail_field(work, "night", ": give either value_date or night.");
    if (line->rows > 1u && !work->has_night) ask_lines_fail_field(work, "night", ": required when rows is above 1.");
    if (work->has_value_date && !ask_lines_near(work->value_day, line->booked_day)) {
        ask_lines_fail_field(work, "value_date", too_far);
    }
    if (work->has_night && !ask_lines_near(work->night, line->booked_day)) ask_lines_fail_field(work, "night", too_far);
}

static void ask_lines_shape(const ask_lines_line_work *work) {
    if (work->has_night) {
        work->line->flags |= BOOKS_LINE_AGGREGATE;
        work->line->value_day = work->night;
        return;
    }
    if (work->has_value_date && work->value_day != work->line->booked_day) work->line->value_day = work->value_day;
}

static void ask_lines_prefix(char *room, uint32_t index) {
    core_buf_t text;
    (void)core_buf_init(&text, room, ASK_LINES_PREFIX_BYTES);
    core_buf_put_str(&text, core_str_from_cstr("lines["));
    core_buf_put_u64(&text, index);
    core_buf_put_str(&text, core_str_from_cstr("]."));
    (void)core_buf_cstr(&text);
}

void ask_lines_read_line(args_reader *reader, const json_value_t *record, uint32_t index, books_line_put *line) {
    const json_value_t *root = reader->root;
    ask_lines_naming naming;
    ask_lines_line_work work = {.reader = reader, .line = line, .naming = &naming};
    memset(line, 0, sizeof *line);
    line->rows = 1;
    ask_lines_prefix(work.prefix, index);
    reader->root = record;
    ask_lines_required(&work);
    ask_lines_optional(&work);
    ask_lines_texts(&work);
    if (!args_failing(reader)) ask_lines_days_fit(&work);
    if (!args_failing(reader)) ask_lines_shape(&work);
    reader->root = root;
}
