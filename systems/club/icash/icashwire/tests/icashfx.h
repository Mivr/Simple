#ifndef SYSTEMS_CLUB_ICASH_ICASHWIRE_TESTS_ICASHFX_H
#define SYSTEMS_CLUB_ICASH_ICASHWIRE_TESTS_ICASHFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/icash/icashwire/icashwire.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/pos/catalog/catalog.h"

enum {
    ICASHFX_NOW = 1764964800,
    ICASHFX_COMMANDS_CAP = 256,
    ICASHFX_SCRATCH_BYTES = 16384,
    ICASHFX_ARENA_BYTES = 65536,
    ICASHFX_JSON_BYTES = 65536,
    ICASHFX_NO_FAILURE = 100000
};

typedef struct {
    club_net_outcome_t outcome;
    icash_done_t done;
    size_t commands;
} icashfx_parsed_t;

extern const char icashfx_ses[];

void icashfx_config_default(void);
void icashfx_config_set(const char *key, const char *value);
club_config_t icashfx_config(void);

void icashfx_session_open(icash_session_t *session);
icash_arg_t icashfx_arg(void);
club_net_wanted_t icashfx_wanted(uint16_t operation, const icash_arg_t *arg);

core_str_t icashfx_json(const char *text);
bool icashfx_is(core_str_t text, const char *expected);

void icashfx_arena_cap(size_t cap);
void icashfx_fail_at(size_t index);
size_t icashfx_count(void);
const ev_t *icashfx_command(size_t index);
bool icashfx_command_is(size_t index, uint16_t type, const void *payload, size_t bytes);
icashfx_parsed_t icashfx_parse_body(icash_session_t *session, uint16_t operation, const icash_arg_t *arg, uint16_t http,
                                    core_str_t body);
icashfx_parsed_t icashfx_parse(icash_session_t *session, uint16_t operation, const icash_arg_t *arg, const char *json);

bool icashfx_build_in(icash_session_t *session, const club_net_wanted_t *wanted, size_t cap, club_request_t *request);
bool icashfx_build(icash_session_t *session, uint16_t operation, const icash_arg_t *arg, club_request_t *request);
bool icashfx_request_is(const club_request_t *request, const char *path, const char *body);

void icashfx_catalog_open(void);
club_slices_t icashfx_slices(void);
const pos_slice_t *icashfx_pos(void);
uint32_t icashfx_request_add(const char *name, int32_t price_cents);
uint32_t icashfx_request_change(const pos_request_change_t *request);
uint32_t icashfx_key_of(uint32_t pos_id);
void icashfx_change_done(uint32_t change, uint32_t rev, uint32_t pos_id);
void icashfx_change_refused(uint32_t change, uint32_t rev);

pos_put_item_t icashfx_put_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, const char *inv);
pos_put_name_t icashfx_put_name(uint32_t pos_id, const char *name, uint8_t flags);
pos_group_t icashfx_put_group(uint32_t group, const char *name, uint8_t flags);
sales_receipt_t icashfx_receipt(uint32_t receipt, int64_t night_utc, uint8_t status, uint8_t kind, uint8_t reg);
icash_listed_t icashfx_listed(uint8_t pass, uint32_t prev_id, uint8_t flags, const uint32_t *ids, uint8_t count);

#endif
