#ifndef LABOURTOOL_SRC_REPORT_H
#define LABOURTOOL_SRC_REPORT_H

#include "systems/club/staff/labourtool/src/labourtool_internal.h"

typedef struct {
    labourtool_run_t *run;
    labourtool_page_t page;
    labourtool_range_t range;
    uint32_t person;
    size_t n_findings;
} labourtool_report_t;

typedef struct {
    int32_t worked;
    int32_t converted;
    int64_t longest_rest_s;
} labourtool_week_t;

size_t labourtool_collect_findings(const labourtool_run_t *run, int32_t from_day, int32_t to_day);
void labourtool_put_finding(core_buf_t *text, const labourtool_run_t *run, const contracts_finding_t *finding);
void labourtool_put_finding_when(core_buf_t *text, const labourtool_run_t *run, const contracts_finding_t *finding);
void labourtool_week_totals(const labourtool_run_t *run, uint32_t person, int32_t monday, labourtool_week_t *out);
int32_t labourtool_period_converted(const labourtool_run_t *run, const contracts_contract_t *contract,
                                    int32_t from_day, int32_t to_day, contracts_minutes_t *sums);

void labourtool_report_person(labourtool_report_t *report, uint32_t person);
void labourtool_report_findings(labourtool_report_t *report, uint32_t person, bool with_months);
void labourtool_report_undeclared(labourtool_report_t *report);
#endif
