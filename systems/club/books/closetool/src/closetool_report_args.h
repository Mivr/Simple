#ifndef CLOSETOOL_SRC_REPORT_ARGS_H
#define CLOSETOOL_SRC_REPORT_ARGS_H

#include "systems/club/books/closetool/src/closetool_internal.h"

typedef struct {
    int32_t month;
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    uint8_t review;
    uint16_t currency;
    bool other_groups;
    bool checked;
    uint32_t file;
    uint32_t first_z;
    uint32_t last_z;
    uint32_t z_count;
    int64_t amounts[FISCAL_AMOUNTS];
    uint16_t rates[FISCAL_RATES];
} closetool_report_args_t;

bool closetool_read_figures(const json_value_t *args, closetool_report_args_t *out, core_buf_t *text);
bool closetool_read_review(const json_value_t *args, closetool_report_args_t *out, core_buf_t *text);
bool closetool_read_report_args(closetool_run_t *run, const json_value_t *args, closetool_report_args_t *out,
                                core_buf_t *text);
#endif
