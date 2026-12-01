#ifndef CLOSETOOL_H
#define CLOSETOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcp/mcp.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthcheck/monthcheck.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/invoices/invoices/invoices.h"

enum {
    CLOSETOOL_TEXT_BUDGET = 24000,
    CLOSETOOL_NOT_SHOWN_RESERVE = 128,
    CLOSETOOL_PAGE_ROWS = 512,
    CLOSETOOL_REGISTERS = 3,
    CLOSETOOL_DEVICE_MONTHS_SHOWN = 3,
    CLOSETOOL_VAT_REGISTERED = 1,
    CLOSETOOL_FACTS_CAP = 8,
    CLOSETOOL_TOOLCTX_LIMIT = 1048576
};

typedef struct {
    club_env_t env;
    invoices_requests_t invoice_requests;
    monthcheck_inputs_t inputs;
    monthcheck_t check;
    monthend_figures_t figures;
    fiscal_compare_t compare;
    fiscal_device_check_t device_checks[FISCAL_DEVICES_CAP];
    fiscal_register_month_t registers[CLOSETOOL_REGISTERS];
    uint32_t rows[CLOSETOOL_PAGE_ROWS];
    ev_t facts[CLOSETOOL_FACTS_CAP];
} closetool_ctx_t;

_Static_assert(sizeof(closetool_ctx_t) <= CLOSETOOL_TOOLCTX_LIMIT, "the context fits the root's tool memory");
_Static_assert(CLOSETOOL_FACTS_CAP >= MONTHEND_MAX_EMIT, "every fact of one command is read back");
_Static_assert(CLOSETOOL_FACTS_CAP >= FISCAL_MAX_EMIT, "every fact of one command is read back");
_Static_assert(CLOSETOOL_REGISTERS == SALES_REG_OTHER, "one register month per register kind");

extern const club_toolset_t closetool_toolset;
#endif
