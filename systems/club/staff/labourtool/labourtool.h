#ifndef LABOURTOOL_H
#define LABOURTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcp/mcp.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/staff/contracts/contracts.h"

enum {
    LABOURTOOL_TEXT_BUDGET = 24000,
    LABOURTOOL_NOT_SHOWN_RESERVE = 128,
    LABOURTOOL_REPORT_MONTHS_MAX = 4,
    LABOURTOOL_COVERAGE_NIGHTS_MAX = 31,
    LABOURTOOL_FINDINGS_MAX = 512,
    LABOURTOOL_FACTS_CAP = 8,
    LABOURTOOL_TOOLCTX_LIMIT = 1048576
};

typedef struct {
    club_env_t env;
    contracts_coverage_t coverage;
    contracts_fingerprint_t fingerprint;
    const contracts_contract_t *contracts[CONTRACTS_CAP];
    contracts_finding_t findings[LABOURTOOL_FINDINGS_MAX];
    contracts_row_t rows[CONTRACTS_STAGING_CAP];
    ev_t facts[LABOURTOOL_FACTS_CAP];
} labourtool_ctx_t;

_Static_assert(sizeof(labourtool_ctx_t) <= LABOURTOOL_TOOLCTX_LIMIT, "the context fits the root's tool memory");
_Static_assert(LABOURTOOL_FACTS_CAP >= CONTRACTS_MAX_EMIT, "every fact of one command is read back");

extern const club_toolset_t labourtool_toolset;
#endif
