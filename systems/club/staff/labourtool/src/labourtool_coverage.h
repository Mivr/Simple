#ifndef LABOURTOOL_SRC_COVERAGE_H
#define LABOURTOOL_SRC_COVERAGE_H

#include "systems/club/staff/labourtool/src/labourtool_internal.h"

typedef struct {
    uint32_t receipts;
    int64_t cents;
} labourtool_takings_t;

bool labourtool_cover_night(const labourtool_run_t *run, int32_t night);
labourtool_takings_t labourtool_takings(const contracts_cover_t *cover);
bool labourtool_has_receipts(const contracts_coverage_t *coverage);
bool labourtool_any_fails(const contracts_coverage_t *coverage);
bool labourtool_any_incomplete(const contracts_coverage_t *coverage);
void labourtool_put_failures(core_buf_t *text, const contracts_coverage_t *coverage);
void labourtool_put_incomplete_registers(core_buf_t *text, const contracts_coverage_t *coverage);
void labourtool_put_register_detail(core_buf_t *text, const labourtool_run_t *run, uint8_t reg);
bool labourtool_coverage_range(labourtool_run_t *run, int32_t from_day, int32_t to_day, size_t offset,
                               core_buf_t *text);
#endif
