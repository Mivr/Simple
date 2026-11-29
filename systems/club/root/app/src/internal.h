#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/root/app/app.h"

hub_out_t app_plain_out(app_t *a);

hub_out_t app_tool_out(app_t *a);

club_sink_t app_tool_sink(app_t *a);

bool app_flush(app_t *a);

bool app_end_call(app_t *a);

void app_count_run(app_t *a, hub_rc_t rc);

app_rc_t app_bind_toolsets(app_t *a);

app_rc_t app_self_test(app_t *a);

void app_read_caller(app_t *a);

bool app_admit(void *ctx, size_t toolset, size_t tool, core_buf_t *text);
