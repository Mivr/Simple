#ifndef APP_TESTS_APPFX_H
#define APP_TESTS_APPFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/rt/ev/ev.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/root/app/app.h"

enum { FX_LOG_MAX = 512 };

int64_t fx_now(void);
bool fx_start(void);
bool fx_credentials(app_t *a, const char *text);
bool fx_credentials_with_access(app_t *a, const char *mode, const char *extra);
bool fx_access_log(app_t *a);
ports_kfs_t fx_fs(void);
ports_wall_t fx_wall(void);
ports_wall_t fx_unsynced_wall(void);
ports_clock_t fx_mono(void);
uint64_t fx_mono_now(void);
void fx_advance(uint64_t ms);
void fx_unsync(void);
void fx_set_now(int64_t utc_sec);
bool fx_arm(simfs_fault_kind_t kind, uint64_t arg);
uint64_t fx_fsyncs(void);
uint64_t fx_file_size(core_str_t name);
bool fx_write_raw(const char *name, const void *p, size_t n);

void fx_clear(void);
void fx_brand(uint8_t brand, const char *name, const char *url_base);
void fx_event(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name);
void fx_bad_event(unsigned n);
void fx_drop(unsigned n);
void fx_fact_record(void);
void fx_push(const ev_t *e);
const void *fx_records(size_t *len);
size_t fx_n_records(void);
bool fx_write_records(const char *name);

core_str_t fx_serve(app_t *a, const char *raw, size_t len, bool peer_done, app_serve_t *kind);
const char *fx_post(const char *headers, const char *body);
const char *fx_caller(const char *email);
core_str_t fx_call(app_t *a, const char *headers, const char *tool, const char *arguments, app_serve_t *kind);
core_str_t fx_call_as(app_t *a, const char *email, const char *tool, const char *arguments);
core_str_t fx_act(app_t *a, const char *headers, const char *family, const char *action, const char *arguments,
                  app_serve_t *kind);
core_str_t fx_act_as(app_t *a, const char *email, const char *family, const char *action, const char *arguments);
core_str_t fx_list_with(app_t *a, const char *arguments);
core_str_t fx_list(app_t *a);
core_str_t fx_keep(core_str_t s, unsigned slot);

unsigned fx_status(core_str_t response);
const json_value_t *fx_json_body(core_str_t response);
const json_value_t *fx_at(const json_value_t *v, const char *key);
bool fx_str_is(const json_value_t *v, const char *want);
core_str_t fx_tool_text(core_str_t response);
bool fx_tool_error(core_str_t response);
bool fx_text_is(core_str_t response, const char *want);
bool fx_text_starts(core_str_t response, const char *want);
const json_value_t *fx_tool_result(core_str_t response);
int64_t fx_count(core_str_t response);
bool fx_lists(core_str_t response, size_t i, const char *name);

size_t fx_read_log(ev_t *out, size_t cap);

const char *fx_jwt(const char *payload_json);
#endif
