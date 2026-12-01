#ifndef BOOKTOOL_SRC_INTERNAL_H
#define BOOKTOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/books/booktool/booktool.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/people/people/people.h"

enum {
    BOOKTOOL_ARG_NAME_SHOWN = 64,
    BOOKTOOL_FIELD_NAME_BYTES = 48,
    BOOKTOOL_CENTS_PER_UNIT = 100,
    BOOKTOOL_PERCENT = 100,
    BOOKTOOL_CURRENCY_EUR = 978,
    BOOKTOOL_FILE_MAX = 8192,
    BOOKTOOL_LINE_COUNT_MAX = 8192,
    BOOKTOOL_SHORT_MAX = 65535,
    BOOKTOOL_STATEMENT_RANGE_DAYS = 400,
    BOOKTOOL_LINE_AMOUNT_UNITS = 1000000,
    BOOKTOOL_BALANCE_UNITS = 100000000,
    BOOKTOOL_IBAN_TEXT_MAX = 42,
    BOOKTOOL_MONTHS_SHOWN = 3,
    BOOKTOOL_MD5_DIGITS = 32
};

typedef enum { BOOKTOOL_ARG_ABSENT, BOOKTOOL_ARG_GIVEN, BOOKTOOL_ARG_BAD } booktool_arg_t;

typedef enum { BOOKTOOL_ANSWERED, BOOKTOOL_REFUSED, BOOKTOOL_NO_FACT, BOOKTOOL_NOT_RECORDED } booktool_outcome_t;

typedef enum {
    BOOKTOOL_OBJECT_ACCOUNT,
    BOOKTOOL_OBJECT_STATEMENT,
    BOOKTOOL_OBJECT_LINE,
    BOOKTOOL_OBJECT_TEXT
} booktool_object_t;

typedef struct {
    booktool_outcome_t outcome;
    uint8_t reason;
    size_t fact;
} booktool_result_t;

typedef struct {
    uint16_t command;
    uint16_t fact;
    uint32_t owner;
    uint8_t field;
} booktool_text_target_t;

typedef struct {
    booktool_object_t object;
    uint8_t reason;
    uint8_t account;
    uint32_t subject;
    int32_t day;
} booktool_refusal_t;

typedef struct {
    const char *one;
    const char *many;
} booktool_noun_t;

typedef struct {
    booktool_ctx_t *ctx;
    const bankbook_slice_t *book;
    const monthend_slice_t *months;
    const invoices_slice_t *invoices;
    const recon_slice_t *recon;
    const ledger_slice_t *ledger;
    const ledger_texts_t *ledger_texts;
    const invoices_texts_t *invoice_texts;
    const payreq_slice_t *requests;
    const people_slice_t *people;
    int64_t now_utc;
    int32_t today;
} booktool_run_t;

typedef bool (*booktool_body_t)(booktool_run_t *run, const json_value_t *args, core_buf_t *text);

void booktool_put(core_buf_t *text, const char *literal);
void booktool_put_line(core_buf_t *text, const char *line);
bool booktool_fail(core_buf_t *text, const char *message);
void booktool_put_u64(core_buf_t *text, uint64_t value);
void booktool_put_count(core_buf_t *text, uint64_t count, booktool_noun_t noun);
void booktool_put_amount(core_buf_t *text, int64_t cents);
void booktool_put_code(core_buf_t *text, uint16_t currency);
void booktool_put_sum(core_buf_t *text, int64_t cents, uint16_t currency);
void booktool_put_money(core_buf_t *text, int64_t cents, uint16_t currency);
void booktool_put_date(core_buf_t *text, int32_t day);
void booktool_put_month(core_buf_t *text, int32_t day);
void booktool_put_label(core_buf_t *text, const bankbook_slice_t *book, uint8_t account);
void booktool_put_arg_name(core_buf_t *text, core_str_t name);
void booktool_put_account_line(core_buf_t *text, const booktool_run_t *run, uint8_t account);
void booktool_put_words(core_buf_t *text, const booktool_run_t *run, const booktool_refusal_t *refusal);
bool booktool_refuse(core_buf_t *text, const booktool_run_t *run, const booktool_refusal_t *refusal);
bool booktool_refuse_with(core_buf_t *text, const char *words);
bool booktool_close_refusal(core_buf_t *text, size_t start);
bool booktool_not_recorded(core_buf_t *text, const char *done);

bool booktool_args_object(const json_value_t *args, core_buf_t *text);
bool booktool_args_known(const json_value_t *args, const char *prefix, const char *const *names, size_t n_names,
                         core_buf_t *text);
const json_value_t *booktool_arg(const json_value_t *args, const char *name);
bool booktool_required(const char *name, core_buf_t *text);
bool booktool_whole_number(const json_value_t *value, uint32_t min, uint32_t max, uint32_t *out);
void booktool_put_bad_whole(core_buf_t *text, const char *name, uint32_t min, uint32_t max);
bool booktool_cents(const json_value_t *value, int64_t max_cents, int64_t *cents);
bool booktool_printable(core_str_t value);
bool booktool_day_of(const json_value_t *value, int32_t *day);
booktool_arg_t booktool_arg_day(const json_value_t *args, const char *key, const char *name, int32_t *day,
                                core_buf_t *text);
booktool_arg_t booktool_arg_month(const json_value_t *args, int32_t *month_first, core_buf_t *text);
booktool_arg_t booktool_arg_account(const booktool_run_t *run, const json_value_t *args, uint8_t *account,
                                    core_buf_t *text);
booktool_arg_t booktool_arg_balance(const json_value_t *args, const char *key, const char *name, int64_t *cents,
                                    core_buf_t *text);
booktool_arg_t booktool_arg_file(const booktool_run_t *run, const json_value_t *args, const char *name,
                                 uint32_t *file, core_buf_t *text);
booktool_arg_t booktool_arg_statement(const booktool_run_t *run, const json_value_t *args, uint16_t *statement,
                                      core_buf_t *text);
void booktool_put_no_statement(core_buf_t *text, uint32_t statement);
size_t booktool_compact(core_str_t raw, char *out, size_t cap);

const ev_type_t *booktool_row(uint16_t type);
booktool_result_t booktool_submit(booktool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                  uint16_t expected);
bool booktool_fact(const booktool_ctx_t *ctx, const booktool_result_t *result, uint16_t type, void *payload,
                   size_t bytes);
bool booktool_send_text(booktool_ctx_t *ctx, uint32_t line, uint8_t field, core_str_t value,
                        booktool_result_t *stopped);
bool booktool_send_parts(booktool_ctx_t *ctx, const booktool_text_target_t *target, core_str_t value,
                         booktool_result_t *stopped);
bool booktool_ref_of(core_str_t text, uint8_t ref[BANKBOOK_REF_BYTES]);
int32_t booktool_first_closed_month(const booktool_run_t *run, int32_t from_day, int32_t to_day);

bool booktool_list_accounts(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_set_account(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_submit_statement(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_submit_lines(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_list_lines(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_suggest(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_apply(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_match(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_unmatch(booktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool booktool_void(booktool_run_t *run, const json_value_t *args, core_buf_t *text);

bool booktool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, booktool_body_t body);
bool booktool_accounts_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_set_account_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_submit_statement_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_submit_lines_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_lines_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_suggest_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_apply_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_match_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_unmatch_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool booktool_void_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
