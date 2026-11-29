#ifndef CALTOOL_H
#define CALTOOL_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcp/mcp.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/calendar/cal/cal.h"

typedef struct {
    const cal_slice_t *cal;
    int64_t now_utc;
} caltool_ctx_t;

extern const mcp_tool_t caltool_tools[];
extern const size_t caltool_n_tools;

enum { CALTOOL_FIND_NIGHTS_MAX = 62, CALTOOL_FIND_SHOWN_MAX = 100 };

typedef struct {
    const cal_slice_t *cal;
    const club_call_t *call;
} caltool_bound_t;

extern const club_toolset_t caltool_toolset;
#endif
