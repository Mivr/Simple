#ifndef LIB_FMT_MCPWRAP_SRC_MCPWRAP_INTERNAL_H
#define LIB_FMT_MCPWRAP_SRC_MCPWRAP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"

enum { MCPWRAP_PHASE_IDLE = 0, MCPWRAP_PHASE_ROUTE = 1, MCPWRAP_PHASE_ANSWER = 2 };

enum { MCPWRAP_STATUS_BAD_REQUEST = 400, MCPWRAP_STATUS_INTERNAL = 500, MCPWRAP_INVALID_REQUEST = -32600 };

bool mcpwrap_buffer_fresh(const core_buf_t *buffer);
bool mcpwrap_view_sound(const mcpwrap_server *server);
void mcpwrap_start(mcpwrap_server *server, uint8_t phase, mcpwrap_out *out);
bool mcpwrap_refuse(mcpwrap_out *out);

#endif
