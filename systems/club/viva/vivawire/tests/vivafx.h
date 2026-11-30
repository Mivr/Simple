#ifndef SYSTEMS_CLUB_VIVA_VIVAWIRE_TESTS_VIVAFX_H
#define SYSTEMS_CLUB_VIVA_VIVAWIRE_TESTS_VIVAFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/viva/vivawire/vivawire.h"

enum {
    VIVAFX_WINTER_NOW = 1796032800,
    VIVAFX_SUMMER_NOW = 1784109600,
    VIVAFX_WINTER_FROM = 1795860000,
    VIVAFX_WINTER_TO = 1795946400,
    VIVAFX_SUMMER_FROM = 1783846800,
    VIVAFX_SUMMER_TO = 1783933200,
    VIVAFX_COMMANDS_CAP = 1024,
    VIVAFX_SCRATCH_BYTES = 16384,
    VIVAFX_ARENA_BYTES = 65536,
    VIVAFX_TEXT_BYTES = 262144,
    VIVAFX_NO_FAILURE = 100000
};

typedef struct {
    club_net_outcome_t outcome;
    viva_done_t done;
    size_t commands;
} vivafx_parsed_t;

extern const char vivafx_merchant[];
extern const char vivafx_api_key[];
extern const char vivafx_client[];
extern const char vivafx_secret[];

void vivafx_config_default(void);
void vivafx_config_set(const char *key, const char *value);
club_config_t vivafx_config(void);

viva_arg_t vivafx_arg(int64_t now_utc);
club_net_wanted_t vivafx_wanted(uint16_t operation, const viva_arg_t *arg);
void vivafx_session_token(viva_session_t *session, const char *token, int64_t expires_utc);

void vivafx_text_reset(void);
void vivafx_text_add(const char *part);
core_str_t vivafx_text(void);
core_str_t vivafx_json(const char *text);
bool vivafx_is(core_str_t text, const char *expected);

void vivafx_arena_cap(size_t cap);
void vivafx_fail_at(size_t index);
bool vivafx_payload(size_t index, uint16_t type, void *out, size_t bytes);
uint16_t vivafx_type_at(size_t index);
vivafx_parsed_t vivafx_parse_body(viva_session_t *session, uint16_t operation, const viva_arg_t *arg, uint16_t http,
                                  core_str_t body);
vivafx_parsed_t vivafx_parse(viva_session_t *session, uint16_t operation, const viva_arg_t *arg, const char *json);

bool vivafx_build_in(viva_session_t *session, const club_net_wanted_t *wanted, size_t cap, club_request_t *request);
bool vivafx_build(viva_session_t *session, uint16_t operation, const viva_arg_t *arg, club_request_t *request);
bool vivafx_inside_scratch(const club_request_t *request);
bool vivafx_session_has(const viva_session_t *session, const char *secret);

#endif
