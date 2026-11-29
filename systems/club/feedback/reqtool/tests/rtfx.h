#ifndef REQTOOL_TESTS_RTFX_H
#define REQTOOL_TESTS_RTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/feedback/reqtool/reqtool.h"

enum {
    RTFX_TEXT_CAP = 32768,
    RTFX_TEXT_BUDGET = 24000,
    RTFX_KEPT_FACTS = 512,
    RTFX_NOW = 1795946400,
    RTFX_HOUR = 3600,
    RTFX_DAY = 86400,
    RTFX_MIRA = 1,
    RTFX_TEO = 2,
    RTFX_DARA = 3
};

bool rtfx_open(void);
bool rtfx_open_without(uint8_t missing_slice);
uint32_t rtfx_add_person(const char *name, const char *email);
void rtfx_as(uint32_t person, int64_t now_utc);
void rtfx_fail_submit(size_t nth);
size_t rtfx_submits(void);

void rtfx_args_begin(void);
void rtfx_args_text(const char *key, const char *value, size_t len);
void rtfx_args_str(const char *key, const char *value);
void rtfx_args_number(const char *key, const char *number);
const char *rtfx_args_end(void);

bool rtfx_call(size_t tool, const char *args_json);
bool rtfx_call_bytes(size_t tool, const char *json, size_t len);
bool rtfx_call_raw(size_t tool, const char *args_json, size_t text_cap);
const char *rtfx_text(void);
size_t rtfx_text_len(void);
bool rtfx_is_error(void);

void rtfx_mark(void);
size_t rtfx_new_facts(void);
uint16_t rtfx_new_fact_type(size_t index);
const ev_t *rtfx_new_fact(size_t index);
size_t rtfx_all_facts(void);

bool rtfx_command(uint16_t type, const void *payload, size_t bytes);
const reqtool_ctx_t *rtfx_ctx(void);
const club_env_t *rtfx_env(void);
reqtool_ctx_t *rtfx_bind_target(void);

const char *rtfx_id(uint32_t id);
uint32_t rtfx_new_request(size_t tool, uint32_t person, int64_t at, const char *title, const char *body);
bool rtfx_move(uint32_t person, int64_t at, uint32_t id, const char *status, const char *note);
bool rtfx_comment(uint32_t person, int64_t at, uint32_t id, const char *text);
bool rtfx_call_id(size_t tool, uint32_t person, int64_t at, uint32_t id);
bool rtfx_people(void);

void rtfx_expect_begin(const char *first);
void rtfx_expect_add(const char *more);
const char *rtfx_expected(void);

const char *rtfx_repeat(const char *unit, size_t times);
const char *rtfx_join(const char *first, const char *second);
#endif
