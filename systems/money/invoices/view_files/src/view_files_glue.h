#ifndef SYSTEMS_MONEY_INVOICES_VIEW_FILES_SRC_VIEW_FILES_GLUE_H
#define SYSTEMS_MONEY_INVOICES_VIEW_FILES_SRC_VIEW_FILES_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/invoices/invoices_lines/invoices_lines.h"
#include "systems/money/invoices/view_files/view_files.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

typedef struct view_files_subject {
    const invoices_answered_files *answered;
    invoices_lines_world world;
    core_str_t text;
    core_str_t path;
    core_str_t drive_id;
} view_files_subject;

typedef struct view_files_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_files_plan;

unsigned char *view_files_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const money_invoices_slice *view_files_read_invoices(const ev_view *view);
const money_ledger_shared_ledger *view_files_read_ledger(const ev_view *view);
const money_bank_bank *view_files_read_bank(const ev_view *view);
const money_venue_venue *view_files_read_venue(const ev_view *view);

void view_files_on_answered_files(const ev_view *view, const ev_head *head, const invoices_answered_files *event, ev_out *out);
view_files_plan view_files_plan_for(const view_files_subject *subject, uint32_t tail_bytes);
bool view_files_holds(const view_files_subject *subject);

void view_files_put_refusal(rows *builder, const char *what, uint8_t reason);
void view_files_fill_bad_arguments(rows *builder, const void *subject);
void view_files_fill_broken(rows *builder, const void *subject);
void view_files_fill_file(rows *builder, const void *subject);
void view_files_fill_file_refused(rows *builder, const void *subject);
void view_files_fill_waiting(rows *builder, const void *subject);
void view_files_fill_reading(rows *builder, const void *subject);
void view_files_fill_reading_refused(rows *builder, const void *subject);

#endif
