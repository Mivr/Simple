#ifndef SHIFTTOOL_TESTS_STFX_H
#define SHIFTTOOL_TESTS_STFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/staff/shifttool/shifttool.h"

enum { STFX_TEXT_CAP = 32768, STFX_TEXT_BUDGET = 24000, STFX_LOG_CAP = 8192 };

enum { STFX_ALEX = 1, STFX_SAM = 2, STFX_KIM = 3, STFX_JO = 4, STFX_ROBIN = 5 };

enum { STFX_BARMAN = 1, STFX_HOST = 2, STFX_SECURITY = 3, STFX_DOOR = 4, STFX_DJ = 5 };

static const char STFX_VELVET[] = "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d";
static const char STFX_QUIET[] = "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f";
static const char STFX_FRI[] = "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33";
static const char STFX_LOUNGE[] = "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99";
static const char STFX_SUN[] = "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00";
static const char STFX_FRI2[] = "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10";

bool stfx_open(int64_t now_utc);
void stfx_set_now(int64_t now_utc);
void stfx_set_caller(uint32_t person);
int64_t stfx_local(const char *date, int32_t hour, int32_t minute);
int64_t stfx_now(void);

bool stfx_submit(uint16_t type, const void *payload, size_t bytes);
uint32_t stfx_person(const char *name, const char *email);
bool stfx_remove_person(uint32_t person);
bool stfx_series(const char *uuid, const char *name);
bool stfx_drop_series(const char *uuid);
bool stfx_event(const char *uuid, const char *date, int32_t hour, int32_t minute, int32_t minutes_long,
                const char *name, const char *series);
bool stfx_cancel(const char *uuid, const char *date, int32_t hour, int32_t minute, int32_t minutes_long);
bool stfx_drop_event(const char *uuid);
bool stfx_position(const char *name, int32_t pay_cents);
bool stfx_defaults(const char *series, const shifts_line_t *lines, uint8_t n);
size_t stfx_tick(int64_t now_utc);

bool stfx_scene(void);

const char *stfx_call(const char *tool, const char *arguments, bool *is_error);
const char *stfx_call_ctx(void *ctx, const char *tool, const char *arguments, bool *is_error);
const mcp_tool_t *stfx_tool(const char *tool);
size_t stfx_text_len(void);

size_t stfx_log_len(void);
uint16_t stfx_log_type(size_t at);
bool stfx_log_get(size_t at, void *out, size_t bytes);
const shifts_slice_t *stfx_staff(void);
shifttool_ctx_t *stfx_ctx(void);
club_env_t stfx_env(void);

bool stfx_save(void);
bool stfx_restore(void);
#endif
