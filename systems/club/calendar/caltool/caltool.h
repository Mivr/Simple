#pragma once

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcp/mcp.h"
#include "systems/club/calendar/cal/cal.h"

typedef struct {
    const cal_slice_t *cal;
    int64_t now_utc;
} caltool_ctx_t;

extern const mcp_tool_t caltool_tools[];
extern const size_t caltool_n_tools;
