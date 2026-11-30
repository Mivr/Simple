#ifndef INVTOOL_SRC_INTERNAL_H
#define INVTOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/invoices/invtool/invtool.h"

enum {
    INVTOOL_ARG_NAME_SHOWN = 64,
    INVTOOL_FIRST_DAY = 10957,
    INVTOOL_LAST_DAY = 47481,
    INVTOOL_WORD_FIELDS = 6,
    INVTOOL_CODE_FIRST = INVOICES_FIELD_EIK,
    INVTOOL_CODE_FIELDS = 4,
    INVTOOL_SENT = 0,
    INVTOOL_SEND_FAILED = 0xFF,
    INVTOOL_TOOLS = 9
};

typedef enum { INVTOOL_ARG_ABSENT, INVTOOL_ARG_GIVEN, INVTOOL_ARG_BAD } invtool_arg_t;

typedef enum { INVTOOL_ANSWERED, INVTOOL_REFUSED, INVTOOL_NO_FACT, INVTOOL_NOT_RECORDED } invtool_outcome_t;

typedef enum { INVTOOL_FOR_READING, INVTOOL_FOR_CORRECTION } invtool_purpose_t;

typedef struct {
    invtool_outcome_t outcome;
    uint8_t reason;
    const ev_t *fact;
} invtool_result_t;

typedef struct {
    const char *one;
    const char *many;
} invtool_noun_t;

typedef struct {
    invoices_reading_t reading;
    uint16_t given;
    core_str_t words[INVTOOL_WORD_FIELDS];
    char codes[INVTOOL_CODE_FIELDS][INVOICES_IBAN_MAX];
} invtool_values_t;

typedef struct {
    uint8_t refused;
    bool ibans_full;
} invtool_sent_t;

typedef struct {
    int64_t euro_cents;
    uint32_t invoices;
    uint32_t other;
    uint32_t duplicates;
    uint32_t groups;
    uint8_t status;
} invtool_totals_t;

extern const mcp_tool_t invtool_tools[INVTOOL_TOOLS];

invtool_ctx_t *invtool_bound(void *ctx);
const ev_type_t *invtool_row(uint16_t type);
int32_t invtool_today(const invtool_ctx_t *ctx);
bool invtool_not_available(core_buf_t *text);
bool invtool_finish(const core_buf_t *text, bool *is_error, bool succeeded);

void invtool_put(core_buf_t *text, const char *literal);
void invtool_put_str(core_buf_t *text, core_str_t value);
void invtool_put_u64(core_buf_t *text, uint64_t value);
void invtool_put_line(core_buf_t *text, const char *line);
void invtool_end_line(core_buf_t *text);
bool invtool_fail(core_buf_t *text, const char *message);
void invtool_put_count(core_buf_t *text, uint64_t count, invtool_noun_t noun);
void invtool_put_date(core_buf_t *text, int64_t day);
void invtool_put_time(core_buf_t *text, int64_t utc);
void invtool_put_person(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t person);
void invtool_put_arg_name(core_buf_t *text, core_str_t name);
void invtool_put_hex(core_buf_t *text, const uint8_t *bytes, size_t count);
void invtool_put_or(core_buf_t *text, core_str_t value, bool waiting, const char *fallback);
void invtool_put_field_names(core_buf_t *text, uint32_t fields);
void invtool_put_ids(core_buf_t *text, const uint32_t *ids, size_t count);
size_t invtool_measure_end(core_buf_t *text, size_t mark);

void invtool_put_cents(core_buf_t *text, int64_t cents);
void invtool_put_euro(core_buf_t *text, int64_t cents);
void invtool_put_currency(core_buf_t *text, uint16_t currency);
void invtool_put_amount(core_buf_t *text, int64_t cents, uint16_t currency, bool with_euro);

bool invtool_args_object(const json_value_t *args, core_buf_t *text);
bool invtool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text);
const json_value_t *invtool_arg(const json_value_t *args, const char *name);
bool invtool_whole(const json_value_t *value, uint64_t max, uint64_t *out);
bool invtool_text_ok(core_str_t value);
bool invtool_required(const json_value_t *args, const char *name, core_buf_t *text);
invtool_arg_t invtool_arg_invoice(const invtool_ctx_t *ctx, const json_value_t *args, uint32_t *invoice,
                                  core_buf_t *text);
invtool_arg_t invtool_arg_text(const json_value_t *args, const char *name, size_t max, core_str_t *out,
                               core_buf_t *text);
invtool_arg_t invtool_arg_offset(const json_value_t *args, uint32_t *offset, core_buf_t *text);
bool invtool_bad_date(core_buf_t *text, core_str_t name);
bool invtool_md5_of(const json_value_t *value, uint8_t checksum[INVOICES_CHECKSUM_BYTES]);
bool invtool_day_of(const json_value_t *value, bool clear_allowed, int32_t *day);
bool invtool_cents_of(const json_value_t *value, int32_t *cents);

bool invtool_values_parse(const json_value_t *args, invtool_purpose_t purpose, bool read_outcome,
                          invtool_values_t *values, core_buf_t *text);
bool invtool_value_parse(const json_value_t *value, uint8_t field, invtool_purpose_t purpose,
                         invtool_values_t *values);
bool invtool_code_parse(const json_value_t *value, uint8_t field, invtool_purpose_t purpose,
                        invtool_values_t *values);
void invtool_put_code_error(core_buf_t *text, uint8_t field);
bool invtool_confidence_arg(const json_value_t *args, bool read_outcome, invoices_reading_t *reading,
                            core_buf_t *text);
bool invtool_review_arg(const json_value_t *args, bool read_outcome, invoices_reading_t *reading, core_buf_t *text);
void invtool_values_lengths(invtool_values_t *values, invtool_purpose_t purpose);
invtool_sent_t invtool_values_send(invtool_ctx_t *ctx, uint32_t invoice, const invtool_values_t *values,
                                   core_str_t note);

invtool_result_t invtool_submit(invtool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                uint16_t expected);
uint8_t invtool_send_text(invtool_ctx_t *ctx, uint32_t invoice, uint8_t field, core_str_t value, bool nothing_ok);
bool invtool_put_refusal(core_buf_t *text, invtool_result_t result, const char *what);

uint8_t invtool_request_status(const invtool_ctx_t *ctx, uint32_t request);
bool invtool_entry_voided(const invtool_ctx_t *ctx, uint32_t entry);
void invtool_put_state(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice);
void invtool_put_pay(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice);
void invtool_put_due(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice);
void invtool_put_request_word(core_buf_t *text, uint8_t status);
void invtool_put_file_line(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice);
void invtool_put_invoice_line(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice);
void invtool_put_checks(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice);
void invtool_put_warning(core_buf_t *text, const invtool_ctx_t *ctx);
size_t invtool_warning_bytes(core_buf_t *text, const invtool_ctx_t *ctx);
void invtool_put_iban_warning(core_buf_t *text);
void invtool_put_cash_entry(core_buf_t *text, invtool_ctx_t *ctx, uint32_t entry, bool show_voided);
void invtool_put_cash_candidates(core_buf_t *text, invtool_ctx_t *ctx, uint32_t invoice);
int64_t invtool_linked_euro(const invtool_ctx_t *ctx, size_t linked);
void invtool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset, invtool_noun_t noun);
size_t invtool_put_page(core_buf_t *text, const invtool_ctx_t *ctx, const uint32_t *ids, size_t count, size_t limit);

invtool_totals_t invtool_totals_count(invtool_ctx_t *ctx, uint8_t status, size_t matched);
void invtool_put_totals(core_buf_t *text, const invtool_ctx_t *ctx, const invtool_totals_t *totals);
void invtool_put_field_lines(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice);

bool invtool_submit_invoice_file(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_list_invoice_files_to_read(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_submit_invoice_reading(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_list_invoices(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_get_invoice(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_correct_invoice(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_link_invoice_payment(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_unlink_invoice_payment(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool invtool_mark_not_an_invoice(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
