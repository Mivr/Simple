#ifndef CLOSETOOL_SRC_EXPORT_H
#define CLOSETOOL_SRC_EXPORT_H

#include "systems/club/books/closetool/src/closetool_pnl.h"

typedef struct {
    closetool_page_t page;
    uint32_t rows;
    uint32_t entries;
    uint32_t counts;
    uint32_t not_matched;
    int64_t in_cents;
    int64_t out_cents;
} closetool_csv_t;

typedef void (*closetool_part_t)(closetool_run_t *run, int32_t month, closetool_csv_t *csv);

void closetool_csv_start(closetool_csv_t *csv, core_buf_t *text, size_t offset);
void closetool_csv_begin(closetool_csv_t *csv);
void closetool_csv_end(closetool_csv_t *csv);
void closetool_csv_text(closetool_csv_t *csv, core_str_t value);
void closetool_csv_word(closetool_csv_t *csv, const char *value);
void closetool_csv_amount(closetool_csv_t *csv, int64_t cents);
void closetool_csv_number(closetool_csv_t *csv, uint64_t value);
void closetool_csv_date(closetool_csv_t *csv, int32_t day);
void closetool_csv_next(closetool_csv_t *csv);

core_str_t closetool_file_text(const closetool_run_t *run, uint32_t file, uint8_t field);
void closetool_put_extension(core_buf_t *text, const closetool_run_t *run, uint32_t file);
void closetool_put_invoice_target(core_buf_t *text, const closetool_run_t *run, uint32_t invoice);
void closetool_put_explained(core_buf_t *text, const closetool_run_t *run, uint8_t kind, uint32_t ref);
int64_t closetool_cash_without_documents(const closetool_run_t *run, int32_t month);

void closetool_export_files(closetool_run_t *run, int32_t month, closetool_csv_t *csv);
void closetool_export_bank(closetool_run_t *run, int32_t month, closetool_csv_t *csv);
void closetool_export_fiscal(closetool_run_t *run, int32_t month, closetool_csv_t *csv);
void closetool_export_purchases(closetool_run_t *run, int32_t month, closetool_csv_t *csv);
void closetool_export_cash(closetool_run_t *run, int32_t month, closetool_csv_t *csv);
void closetool_export_manifest(closetool_run_t *run, int32_t month, core_buf_t *text);
#endif
