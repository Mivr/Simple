#ifndef LABOURTOOL_SRC_CONTRACT_ARGS_H
#define LABOURTOOL_SRC_CONTRACT_ARGS_H

#include "systems/club/staff/labourtool/src/labourtool_internal.h"

enum {
    LABOURTOOL_GIVEN_CONTRACT = 1,
    LABOURTOOL_GIVEN_PERSON = 2,
    LABOURTOOL_GIVEN_KIND = 4,
    LABOURTOOL_GIVEN_DAILY = 8,
    LABOURTOOL_GIVEN_START = 16,
    LABOURTOOL_GIVEN_END = 32,
    LABOURTOOL_GIVEN_REFERENCE = 64,
    LABOURTOOL_GIVEN_PERIOD = 128,
    LABOURTOOL_GIVEN_BREAK = 256,
    LABOURTOOL_GIVEN_REGISTER = 512,
    LABOURTOOL_GIVEN_MEDICAL = 1024,
    LABOURTOOL_GIVEN_NIGHT = 2048,
    LABOURTOOL_GIVEN_POSITION = 4096
};

typedef struct {
    uint32_t given;
    bool night_worker;
    contracts_contract_t values;
} labourtool_contract_args_t;

bool labourtool_read_contract_args(const labourtool_run_t *run, const json_value_t *args,
                                   labourtool_contract_args_t *out, core_buf_t *text);
bool labourtool_merge_contract(const labourtool_run_t *run, const labourtool_contract_args_t *read,
                               contracts_contract_t *out, core_buf_t *text);
#endif
