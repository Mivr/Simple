#ifndef APPS_DEMO_ROOT_TESTS_KIT_H
#define APPS_DEMO_ROOT_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/root/demo_root.h"
#include "lib/base/core/str.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/sim/hostsim/hostsim.h"
#include "systems/demo_tally/counts/counts_members/counts_members.h"

enum {
    KIT_TALLY = DEMO_SERVED_TALLY,
    KIT_FRONT = DEMO_SERVED_FRONT,
    KIT_BODY_BYTES = 1024,
    KIT_ORACLE_BYTES = 8192,
    KIT_DAY_S = 86400,
    KIT_HOUR_S = 3600
};

typedef struct kit_record {
    uint16_t system;
    uint16_t kind;
    uint8_t type;
    uint8_t reserved[3];
    uint32_t bytes;
    uint32_t payload_bytes;
    const unsigned char *payload;
} kit_record;

typedef bool (*kit_visit_fn)(void *context, const kit_record *record);

extern hostsim kit_sim;

bool kit_bare(const root_config *config);
bool kit_bare_with(const root_config *config, const char *credentials);
bool demo_root_kit_init(const root_config *config);
bool kit_serving(const root_config *config);
bool kit_quiet(void);
bool kit_stopped(void);
uint32_t demo_root_kit_post(uint64_t at_ms, const char *path, const char *token_name, const char *body);
uint32_t kit_call(uint64_t at_ms, const char *body);
uint32_t demo_root_kit_get(uint64_t at_ms, const char *path);
uint32_t kit_tool(uint64_t at_ms, const char *action, const char *arguments);
const char *kit_tool_body(const char *action, const char *arguments);
bool kit_answered(uint32_t client, const char *body, const char *text, bool is_error);
bool kit_tool_answered(uint32_t client, const char *action, const char *arguments, const char *text);
bool kit_answer_has(uint32_t client, const char *text);
uint32_t kit_answers_in(uint32_t client);
uint16_t kit_status_of(uint32_t client);
uint32_t demo_root_kit_said(const char *text);
const signin_store *kit_keys(void);
const counts_members_book *kit_members(void);
int64_t kit_total(uint32_t counter);
bool demo_root_kit_records(kit_visit_fn visit, void *context);
uint32_t kit_kinds_in_file(uint16_t system, uint16_t kind);
uint64_t demo_root_kit_file_bytes(void);
bool kit_replays_same(void);

core_str_t kit_oracle(const char *body, const char *text, bool is_error);
uint16_t kit_oracle_status(void);

#endif
