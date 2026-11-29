#ifndef RESVTOOL_TESTS_RVTFX_H
#define RESVTOOL_TESTS_RVTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/reservations/resvtool/resvtool.h"

enum {
    RVTFX_TEXT_CAP = 32768,
    RVTFX_TEXT_BUDGET = 24000,
    RVTFX_NOW = 1795946400,
    RVTFX_MINUTE = 60,
    RVTFX_HOUR = 3600,
    RVTFX_DAY = 86400,
    RVTFX_OPENING = 1796500800,
    RVTFX_LATE = 1796518800,
    RVTFX_PAST = 1795291200,
    RVTFX_CREATED = 1795197840,
    RVTFX_MIRA = 1,
    RVTFX_TEO = 2,
    RVTFX_DARA = 3,
    RVTFX_WINTER = 0x5f,
    RVTFX_AFTER = 0x60,
    RVTFX_GONE = 0x61,
    RVTFX_DRAFT = 0x62
};

typedef struct {
    unsigned resv;
    unsigned event;
    const char *table;
    uint8_t party;
    uint16_t arrival;
    uint8_t status;
    int64_t updated_utc;
    int64_t cancelled_utc;
    const char *lang;
    const char *text[RESV_TEXT_FIELDS];
} rvtfx_row_t;

bool rvtfx_open(void);
bool rvtfx_open_without(uint8_t missing_slice);
bool rvtfx_staff(void);
void rvtfx_as(uint32_t person, int64_t now_utc);
void rvtfx_fail_submit(size_t nth);
size_t rvtfx_submits(void);

void rvtfx_event_id(uint8_t id[16], unsigned n);
void rvtfx_resv_id(uint8_t id[16], unsigned n);
const char *rvtfx_event_text(unsigned n);
const char *rvtfx_resv_text(unsigned n);
const char *rvtfx_uuid(const uint8_t id[16]);
bool rvtfx_event(unsigned n, int64_t start_utc, int64_t end_utc, const char *name);
bool rvtfx_named_draft(unsigned n, const char *name);
bool rvtfx_standard(void);

rvtfx_row_t rvtfx_row(unsigned resv, unsigned event, const char *table, uint8_t party, uint16_t arrival);
rvtfx_row_t rvtfx_ana(void);
rvtfx_row_t rvtfx_ben(void);
bool rvtfx_put(const rvtfx_row_t *row);
bool rvtfx_apply(uint32_t change);
bool rvtfx_fail(uint32_t change, const char *reason);
bool rvtfx_request(const resv_request_t *request);
bool rvtfx_tick(int64_t now_utc);
uint32_t rvtfx_last_change(void);
const resv_slice_t *rvtfx_core(void);
const resv_texts_t *rvtfx_texts(void);

void rvtfx_args_begin(void);
void rvtfx_args_text(const char *key, const char *value, size_t len);
void rvtfx_args_str(const char *key, const char *value);
void rvtfx_args_raw(const char *key, const char *json);
const char *rvtfx_args_end(void);

bool rvtfx_call(const char *tool, const char *args_json);
bool rvtfx_call_bytes(const char *tool, const char *json, size_t len);
bool rvtfx_call_capped(const char *tool, const char *args_json, size_t text_cap);
const char *rvtfx_text(void);
size_t rvtfx_text_len(void);
bool rvtfx_is_error(void);
const mcp_tool_t *rvtfx_tool(const char *name);

void rvtfx_mark(void);
size_t rvtfx_new_facts(void);
uint16_t rvtfx_new_fact_type(size_t index);
const ev_t *rvtfx_new_fact(size_t index);
bool rvtfx_new_facts_carry(const char *bytes);

void rvtfx_expect_begin(const char *first);
void rvtfx_expect_add(const char *more);
const char *rvtfx_expected(void);
const char *rvtfx_repeat(const char *unit, size_t times);
const char *rvtfx_number(uint64_t number);

resvtool_ctx_t *rvtfx_spare_ctx(void);
const club_env_t *rvtfx_env(void);

#endif
