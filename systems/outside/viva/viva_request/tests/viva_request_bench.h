#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_BENCH_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_request/viva_request.h"

enum {
    BENCH_SYSTEM = 3,
    BENCH_CALL = 41,
    BENCH_BUDGET_MS = 15000,
    BENCH_SECRETS = 5,
    BENCH_BODY_ROOM = 2 * CRED_BODY_MAX,
    BENCH_PATH_ROOM = 2 * CRED_PATH_MAX,
    BENCH_AUTH_ROOM = 2 * CRED_AUTHORIZATION_MAX,
    BENCH_WINTER_NOW = 1796032800,
    BENCH_SUMMER_NOW = 1784109600,
    BENCH_WINTER_FROM = 1795860000,
    BENCH_WINTER_TO = 1795946400,
    BENCH_SUMMER_FROM = 1783846800,
    BENCH_SUMMER_TO = 1783933200,
    BENCH_OCTOBER_FIRST = 20727,
    BENCH_SEVEN_DAYS_BACK_NOON = 1795428000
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
    core_str_t auth;
    core_str_t body;
} bench_sent;

typedef struct bench_secrets {
    const char *name[BENCH_SECRETS];
    const char *value[BENCH_SECRETS];
    bool taken[BENCH_SECRETS];
} bench_secrets;

typedef struct bench_expected {
    const char *method;
    const char *host;
    const char *path;
    const char *type;
    const char *auth;
    const char *body;
} bench_expected;

extern const char fx_merchant[];
extern const char fx_api_key[];
extern const char fx_client[];
extern const char fx_client_secret[];
extern const char fx_token[];
extern const char fx_merchant_basic[];
extern const char fx_account_basic[];

bool viva_request_bench_open(void);
evtest_kit *viva_request_bench_kit(void);
const viva_parse_config *viva_request_bench_config(void);
void bench_set_config(const viva_parse_config *config);
void bench_no_start(void);
void viva_request_bench_at(int64_t utc_s);
viva_arg viva_request_bench_arg(int64_t now_utc);
viva_arg bench_window(int64_t now_utc, int64_t from_utc, int64_t to_utc);
evtest_rc viva_request_bench_fold(uint16_t kind, const void *payload, uint32_t length);
outcall_go viva_request_bench_go_of(uint16_t operation, const viva_arg *arg);
evtest_rc bench_step_go(const outcall_go *outgoing);
evtest_rc viva_request_bench_go(uint16_t operation, const viva_arg *arg);
uint64_t bench_go_seq(void);
uint32_t viva_request_bench_outputs(void);
bool viva_request_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
bool viva_request_bench_refused(void);
bool bench_sent_of(bench_sent *sent);
bool viva_request_bench_built(uint16_t operation, const viva_arg *arg, bench_sent *sent);
bool viva_request_bench_built_as(uint16_t operation, const viva_arg *arg, const bench_expected *expected);
bool bench_refused_go(uint16_t operation, const viva_arg *arg);
bool viva_request_bench_is(core_str_t text, const char *want);
bool bench_holds(const void *bytes, size_t count, const char *needle);

bool bench_parts_of(const unsigned char *tail, uint32_t length, const outcall_request *fixed, bench_parts *parts);
cred_rc viva_request_bench_fill(core_str_t template_bytes, uint32_t most, const bench_secrets *secrets, core_str_t *out);
const bench_secrets *viva_request_bench_default_secrets(void);
bool bench_fill_sent(bench_sent *sent);
bool bench_sent_is(const bench_sent *sent, const bench_expected *expected);

#endif
