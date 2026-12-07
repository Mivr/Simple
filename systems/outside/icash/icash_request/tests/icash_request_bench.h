#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_BENCH_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_request/icash_request.h"
#include "systems/outside/shared/outside_money/outside_money.h"

enum {
    BENCH_SYSTEM = 3,
    BENCH_CALL = 41,
    BENCH_BUDGET_MS = 10000,
    BENCH_NOW = 1764964800,
    BENCH_SECRETS = 5,
    BENCH_BODY_ROOM = 2 * CRED_BODY_MAX,
    BENCH_PATH_ROOM = 2 * CRED_PATH_MAX,
    BENCH_EXPECTED_ROOM = 4096,
    FX_DRINKS = 9,
    FX_COFFEE = 12,
    FX_NEW_GROUP = 30,
    FX_UNIT = 1,
    FX_TAX_GROUP = 2
};

typedef struct bench_parts {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} bench_parts;

typedef struct bench_sent {
    outcall_request fixed;
    bench_parts parts;
    core_str_t path;
    core_str_t body;
} bench_sent;

typedef struct bench_secrets {
    const char *name[BENCH_SECRETS];
    const char *value[BENCH_SECRETS];
    bool taken[BENCH_SECRETS];
} bench_secrets;

extern const char fx_head[];
extern const char fx_ses[];
extern const char fx_ses_value[];
extern const char fx_sell[];
extern const char fx_mojito[];

bool icash_request_bench_open(void);
evtest_kit *icash_request_bench_kit(void);
const icash_request_session *bench_session(void);
const outside_money_money *icash_request_bench_money(void);
bool icash_request_bench_preset(const icash_request_session *image);
bool bench_session_open(void);
void icash_request_bench_at(int64_t utc_s);
void icash_request_bench_refusing(bool enabled);
evtest_rc icash_request_bench_fold(uint16_t kind, const void *payload, uint32_t length);
icash_arg icash_request_bench_arg(void);
outcall_go bench_go_of(uint16_t operation, const icash_arg *arg);
evtest_rc icash_request_bench_step_go(const outcall_go *outgoing);
evtest_rc icash_request_bench_go(uint16_t operation, const icash_arg *arg);
uint64_t icash_request_bench_go_seq(void);
outcall_done bench_done_of(uint32_t call, uint16_t operation, uint8_t outcome, uint8_t answer);
evtest_rc bench_step_done(const outcall_done *done);
evtest_rc icash_request_bench_start(void);
uint32_t icash_request_bench_outputs(void);
bool icash_request_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
bool bench_output_of(uint16_t kind, void *into, uint32_t length);
bool icash_request_bench_refused(void);
bool icash_request_bench_result(outcall_result *result);
bool icash_request_bench_sent_of(bench_sent *sent);
bool bench_built(uint16_t operation, const icash_arg *arg, bench_sent *sent);
bool bench_built_as(uint16_t operation, const icash_arg *arg, const char *method_name, const char *body);
const char *bench_joined(const char *const *parts);
bool icash_request_bench_is(core_str_t text, const char *want);

bool icash_request_bench_parts_of(const unsigned char *tail, uint32_t length, const outcall_request *fixed, bench_parts *parts);
cred_rc icash_request_bench_fill(core_str_t template_bytes, uint32_t most, const bench_secrets *secrets, core_str_t *out);
const bench_secrets *icash_request_bench_default_secrets(void);

bool fx_group(uint32_t group, const char *name, int32_t order, uint8_t flags);
bool fx_group_cut(uint32_t group, const char *name, int32_t order);
bool fx_item(uint32_t key, uint32_t pos_id);
uint32_t fx_add(uint32_t change, uint32_t key, const char *name, int32_t price_cents);
uint32_t fx_add_in(uint32_t change, uint32_t key, int32_t price_cents, uint32_t group);
uint32_t fx_update(uint32_t change, uint32_t key, const pos_change_set *base, const char *name);
bool fx_change_done(uint32_t change, uint32_t key, uint32_t pos_id);
bool fx_change_failed(uint32_t change, uint32_t rev);
pos_category_change_set fx_category_of(uint32_t change, uint32_t group, uint16_t order, uint8_t mask);
bool fx_category(const pos_category_change_set *base, uint8_t kind, const char *name);
bool fx_category_failed(uint32_t change, uint32_t rev);
bool fx_category_done(uint32_t change, uint32_t group, uint32_t pos_group);
icash_arg fx_push_arg(uint32_t change, uint32_t rev, uint32_t group);

#endif
