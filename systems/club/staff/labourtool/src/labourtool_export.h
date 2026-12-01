#ifndef LABOURTOOL_SRC_EXPORT_H
#define LABOURTOOL_SRC_EXPORT_H

#include "systems/club/staff/labourtool/src/labourtool_report.h"

typedef struct {
    labourtool_run_t *run;
    labourtool_page_t page;
    int32_t month;
    labourtool_range_t range;
} labourtool_export_t;

void labourtool_put_csv(core_buf_t *text, core_str_t field);
void labourtool_put_csv_name(core_buf_t *text, const labourtool_run_t *run, uint32_t person);
void labourtool_put_csv_position(core_buf_t *text, const labourtool_run_t *run, uint8_t position);
void labourtool_put_contract_id(core_buf_t *text, const labourtool_run_t *run, uint32_t person, int32_t night);
void labourtool_put_minutes(core_buf_t *text, const contracts_minutes_t *minutes);
void labourtool_export_schedule(labourtool_export_t *export_part);
void labourtool_export_hours(labourtool_export_t *export_part);
void labourtool_export_periods(labourtool_export_t *export_part);
#endif
