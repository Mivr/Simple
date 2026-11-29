#ifndef SYNCTOOL_SRC_IMPL_H
#define SYNCTOOL_SRC_IMPL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/root/synctool/synctool.h"

enum {
    SYNCTOOL_ECHO_BYTES = 64,
    SYNCTOOL_FACTS_CAP = 2,
    SYNCTOOL_LAST_DAY = 84005,
    SYNCTOOL_DAY_SECONDS = 86400
};

extern const mcp_tool_t synctool_tools[];
extern const size_t synctool_n_tools;

bool synctool_get_sync_status(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

bool synctool_sync_now(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

void synctool_put(core_buf_t *text, const char *literal);

void synctool_put_echo(core_buf_t *text, core_str_t value);

void synctool_put_error(core_buf_t *text, bool *is_error, const char *message);

void synctool_put_bad_argument(core_buf_t *text, bool *is_error, core_str_t key, const char *rest);

bool synctool_same_name(const char *name, core_str_t value);

bool synctool_arguments_are_an_object(const json_value_t *args);

void synctool_put_time(core_buf_t *text, int64_t utc);

void synctool_put_outcome(core_buf_t *text, uint8_t outcome);

void synctool_put_status_line(core_buf_t *text, const club_env_t *env, const club_adapter_t *adapter);
#endif
