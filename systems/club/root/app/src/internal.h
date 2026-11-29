#ifndef APP_SRC_INTERNAL_H
#define APP_SRC_INTERNAL_H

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

void app_take_unchecked_email(app_t *a, core_str_t token);

bool app_check_caller(app_t *a);

app_rc_t app_open_access(app_t *a);

void app_access_start(app_t *a, int64_t now_utc);

void app_access_reset(app_t *a);

void app_access_log_request(app_t *a, tokencheck_verdict_t verdict);

void app_access_log_keys(app_t *a, const club_net_done_t *done);

bool app_is_access(const club_adapter_t *adapter);

bool app_admit(void *ctx, size_t toolset, size_t tool, core_buf_t *text);

void app_net_signal(void *ctx, const ev_t *signal);

void app_net_reset(app_t *a);

app_rc_t app_open_adapters(app_t *a);

const club_adapter_t *app_adapter_by_id(uint8_t id, size_t *index);

void *app_session(app_t *a, size_t index);

bool app_run_plain(app_t *a, const ev_t *input);
#endif
