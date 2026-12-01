#ifndef CLOSETOOL_SRC_INTERNAL_H
#define CLOSETOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/books/closetool/closetool.h"
#include "systems/club/people/people/people.h"

enum {
    CLOSETOOL_ARG_NAME_SHOWN = 64,
    CLOSETOOL_CENTS_PER_UNIT = 100,
    CLOSETOOL_EUR = 978,
    CLOSETOOL_BGN = 975,
    CLOSETOOL_FILE_MAX = 8192,
    CLOSETOOL_SHORT_MAX = 65535,
    CLOSETOOL_OFFSET_MAX = 65535,
    CLOSETOOL_Z_COUNT_MAX = 255,
    CLOSETOOL_FIGURE_UNITS = 100000000,
    CLOSETOOL_REVIEW_MAX = 5,
    CLOSETOOL_LABEL_COLUMN = 35,
    CLOSETOOL_FIGURE_COLUMN = 10,
    CLOSETOOL_KINDS = 2
};

typedef enum { CLOSETOOL_ARG_ABSENT, CLOSETOOL_ARG_GIVEN, CLOSETOOL_ARG_BAD } closetool_arg_t;

typedef enum { CLOSETOOL_ANSWERED, CLOSETOOL_REFUSED, CLOSETOOL_NO_FACT, CLOSETOOL_NOT_RECORDED } closetool_outcome_t;

typedef enum {
    CLOSETOOL_OBJECT_MARK,
    CLOSETOOL_OBJECT_CLOSE,
    CLOSETOOL_OBJECT_REOPEN,
    CLOSETOOL_OBJECT_CLASS,
    CLOSETOOL_OBJECT_DEVICE,
    CLOSETOOL_OBJECT_REPORT
} closetool_object_t;

typedef struct {
    closetool_outcome_t outcome;
    uint8_t reason;
    size_t fact;
} closetool_result_t;

typedef struct {
    closetool_object_t object;
    uint8_t reason;
    uint8_t item;
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    int32_t month_day;
} closetool_refusal_t;

typedef struct {
    closetool_ctx_t *ctx;
    const monthend_slice_t *months;
    const fiscal_slice_t *fiscal;
    const bankbook_slice_t *book;
    const recon_slice_t *recon;
    const ledger_slice_t *ledger;
    const ledger_texts_t *ledger_texts;
    const invoices_slice_t *invoices;
    const invoices_texts_t *invoice_texts;
    const sales_slice_t *sales;
    const cardpay_slice_t *cardpay;
    const people_slice_t *people;
    uint32_t caller;
    int64_t now_utc;
    int32_t today;
    int32_t this_month;
} closetool_run_t;

typedef struct {
    core_buf_t *text;
    size_t offset;
    size_t index;
    size_t shown;
    size_t not_shown;
    size_t limit;
    size_t mark;
} closetool_page_t;

typedef bool (*closetool_body_t)(closetool_run_t *run, const json_value_t *args, core_buf_t *text);

void closetool_put(core_buf_t *text, const char *literal);
void closetool_put_line(core_buf_t *text, const char *line);
void closetool_put_str(core_buf_t *text, core_str_t value);
bool closetool_fail(core_buf_t *text, const char *message);
void closetool_put_u64(core_buf_t *text, uint64_t value);
void closetool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many);
void closetool_put_amount(core_buf_t *text, int64_t cents);
void closetool_put_eur(core_buf_t *text, int64_t cents);
void closetool_put_money(core_buf_t *text, int64_t cents, uint16_t currency);
void closetool_put_rate(core_buf_t *text, uint16_t rate);
void closetool_put_date(core_buf_t *text, int32_t day);
void closetool_put_month(core_buf_t *text, int32_t day);
void closetool_put_clock(core_buf_t *text, int64_t utc);
void closetool_put_person(core_buf_t *text, const closetool_run_t *run, uint32_t person);
void closetool_put_arg_name(core_buf_t *text, core_str_t name);
void closetool_put_padded(core_buf_t *text, const char *label, size_t width);
void closetool_put_column(core_buf_t *text, int64_t cents, bool applies);
size_t closetool_bounded(const char *bytes, size_t cap);
int64_t closetool_magnitude(int64_t value);
int32_t closetool_local_day(int64_t utc);

void closetool_page_start(closetool_page_t *page, core_buf_t *text, size_t offset);
void closetool_page_begin(closetool_page_t *page);
void closetool_page_end(closetool_page_t *page);
void closetool_page_finish(const closetool_page_t *page);

bool closetool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text);
const json_value_t *closetool_arg(const json_value_t *args, const char *name);
bool closetool_required(const char *name, core_buf_t *text);
bool closetool_whole(const json_value_t *value, uint64_t min, uint64_t max, uint64_t *out);
void closetool_put_bad_whole(core_buf_t *text, const char *name, uint64_t min, uint64_t max);
closetool_arg_t closetool_arg_whole(const json_value_t *args, const char *name, uint64_t max, uint64_t *out,
                                    core_buf_t *text);
closetool_arg_t closetool_arg_day(const json_value_t *args, const char *name, bool empty_ok, int32_t *day,
                                  core_buf_t *text);
closetool_arg_t closetool_arg_month(const closetool_run_t *run, const json_value_t *args, int32_t *month_first,
                                    core_buf_t *text);
closetool_arg_t closetool_arg_bool(const json_value_t *args, const char *name, bool *value, core_buf_t *text);
closetool_arg_t closetool_arg_word(const json_value_t *args, const char *name, const char *const *words,
                                   size_t n_words, uint8_t *choice);
closetool_arg_t closetool_arg_note(const json_value_t *args, const char *name, size_t max, core_str_t *note,
                                   core_buf_t *text);
bool closetool_arg_offset(const json_value_t *args, size_t *offset, core_buf_t *text);
bool closetool_cents(const json_value_t *value, int64_t max_cents, int64_t *cents);
bool closetool_text_ok(core_str_t value);
int32_t closetool_previous_month(const closetool_run_t *run);
bool closetool_month_needed(const closetool_run_t *run, const json_value_t *args, bool required, int32_t *month,
                            core_buf_t *text);

uint8_t closetool_account_of(const closetool_run_t *run, core_str_t given);
uint8_t closetool_device_of(const closetool_run_t *run, core_str_t given);
closetool_arg_t closetool_arg_device(const closetool_run_t *run, const json_value_t *args, uint8_t *device,
                                     core_buf_t *text);
void closetool_put_account_label(core_buf_t *text, const closetool_run_t *run, uint8_t account);
void closetool_put_device_label(core_buf_t *text, const closetool_run_t *run, uint8_t device);

const ev_type_t *closetool_row(uint16_t type);
closetool_result_t closetool_submit(closetool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                    uint16_t expected);
bool closetool_fact(const closetool_ctx_t *ctx, const closetool_result_t *result, uint16_t type, void *payload,
                    size_t bytes);

void closetool_put_words(core_buf_t *text, const closetool_run_t *run, const closetool_refusal_t *refusal);
bool closetool_refuse(core_buf_t *text, const closetool_run_t *run, const closetool_refusal_t *refusal);
bool closetool_refuse_start(core_buf_t *text, size_t *start);
bool closetool_refuse_end(core_buf_t *text, size_t start);
bool closetool_not_done(core_buf_t *text, const char *done);

const char *closetool_vendor_word(uint8_t vendor);
const char *closetool_register_word(uint8_t register_kind);
const char *closetool_register_title(uint8_t register_kind);
const char *closetool_kind_word(uint8_t kind);
const char *closetool_source_word(uint8_t source);
const char *closetool_figure_word(uint8_t kind, uint8_t index);
void closetool_put_device_line(core_buf_t *text, const closetool_run_t *run, uint8_t device);
void closetool_put_held(core_buf_t *text, const closetool_run_t *run, uint8_t device, uint8_t kind, int32_t month);
void closetool_put_both_held(core_buf_t *text, const closetool_run_t *run, uint8_t device, int32_t month);
bool closetool_live_waiver(const closetool_run_t *run, int32_t month, uint8_t item, uint8_t subject, uint8_t report);
void closetool_put_waiver(core_buf_t *text, const closetool_run_t *run, const monthend_mark_t *mark);

bool closetool_check(closetool_run_t *run, int32_t month);
void closetool_put_item_line(core_buf_t *text, const closetool_run_t *run, uint8_t item);
void closetool_put_gap(core_buf_t *text, const closetool_run_t *run, const monthcheck_item_t *item);
void closetool_put_register_block(core_buf_t *text, closetool_run_t *run, uint8_t register_kind, int32_t month);
bool closetool_register_in_use(const closetool_run_t *run, uint8_t register_kind, int32_t month);
void closetool_put_outside_device(core_buf_t *text, closetool_run_t *run, uint8_t device, int32_t month);
int64_t closetool_groups_vat(const fiscal_report_t *report);

bool closetool_status(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_confirm(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_devices(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_set_device(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_submit_report(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_fiscal_month(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_set_class(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_pnl(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_export(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_close(closetool_run_t *run, const json_value_t *args, core_buf_t *text);
bool closetool_reopen(closetool_run_t *run, const json_value_t *args, core_buf_t *text);

bool closetool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, closetool_body_t body);
bool closetool_status_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_confirm_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_devices_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_set_device_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_submit_report_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_fiscal_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_set_class_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_pnl_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_export_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_close_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool closetool_reopen_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

#endif
