#ifndef SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_SRC_VIEW_DEVICES_GLUE_H
#define SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_SRC_VIEW_DEVICES_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/money/books/books_labels/books_labels.h"
#include "systems/money/books/view_devices/view_devices.h"

typedef struct view_devices_inputs {
    const fiscal_book *fiscal;
    const monthend_months *months;
    const money_sales_shared_sales *sales;
} view_devices_inputs;

typedef struct view_devices_subject {
    const books_answered *answered;
    view_devices_inputs reads;
    core_str_t text;
} view_devices_subject;

typedef struct view_devices_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[6];
} view_devices_plan;

typedef struct view_devices_refusal {
    uint8_t object;
    uint8_t reason;
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    int32_t month_day;
} view_devices_refusal;

typedef struct view_devices_problems {
    rows *builder;
    bool any;
} view_devices_problems;

typedef struct view_devices_scope {
    const view_devices_inputs *reads;
    int32_t month;
    uint8_t register_kind;
    uint8_t reserved[3];
} view_devices_scope;

enum { VIEW_DEVICES_OBJECT_DEVICE = 0, VIEW_DEVICES_OBJECT_REPORT = 1 };

const fiscal_book *view_devices_read_fiscal(const ev_view *view);
const monthend_months *view_devices_read_months(const ev_view *view);
const money_sales_shared_sales *view_devices_read_sales(const ev_view *view);
unsigned char *view_devices_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void view_devices_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
view_devices_plan view_devices_plan_for(const view_devices_subject *subject, uint32_t tail_bytes);

int64_t view_devices_magnitude(int64_t value);
uint8_t view_devices_held_length(uint8_t length, uint8_t most);
void view_devices_put_rate(rows *builder, uint16_t rate);
void view_devices_put_label(rows *builder, const fiscal_book *book, uint8_t device);
const char *view_devices_vendor_word(uint8_t vendor);
const char *view_devices_register_word(uint8_t register_kind);
const char *view_devices_register_title(uint8_t register_kind);
const char *view_devices_kind_word(uint8_t kind);
const char *view_devices_source_word(uint8_t source);
const char *view_devices_figure_word(uint8_t kind, uint8_t index);
void view_devices_problem(view_devices_problems *problems, const char *first, const char *later);

void view_devices_put_device_line(rows *builder, const fiscal_book *book, uint8_t device);
extern const books_labels_keys view_devices_label_keys;

void view_devices_put_both_held(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month);
void view_devices_put_register_block(rows *builder, const view_devices_inputs *reads, uint8_t register_kind,
                                     int32_t month);
void view_devices_put_comparison(rows *builder, const view_devices_inputs *reads, uint8_t register_kind,
                                 int32_t month);
void view_devices_put_outside_device(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month);
bool view_devices_register_in_use(const fiscal_book *book, uint8_t register_kind, int32_t month);
bool view_devices_mirrored(const books_fiscal_device_set *record, uint8_t register_kind);
void view_devices_put_verdict(rows *builder, const view_devices_scope *scope, const fiscal_compare *compare);
void view_devices_put_figures(rows *builder, const fiscal_compare *compare);

void view_devices_put_words(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal);
void view_devices_put_refusal(rows *builder, const fiscal_book *book, const view_devices_refusal *refusal);

void view_devices_fill_text(rows *builder, const void *subject);
void view_devices_fill_broken(rows *builder, const void *subject);
void view_devices_fill_list(rows *builder, const void *subject);
void view_devices_fill_set(rows *builder, const void *subject);
void view_devices_fill_report(rows *builder, const void *subject);
void view_devices_fill_month(rows *builder, const void *subject);

#endif
