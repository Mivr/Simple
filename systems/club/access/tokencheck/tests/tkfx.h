#ifndef TOKENCHECK_TESTS_TKFX_H
#define TOKENCHECK_TESTS_TKFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/access/tokencheck/tests/tkfx_tokens.h"
#include "systems/club/access/tokencheck/tokencheck.h"

enum {
    TKFX_NBF = 1764964800,
    TKFX_EXP = TKFX_NBF + 600,
    TKFX_NOW = TKFX_NBF + 200,
    TKFX_FETCHED = TKFX_NBF - 1800,
    TKFX_CANARY = 0x5A,
    TKFX_CANARY_BYTES = 64,
    TKFX_EDIT_ROOM = 9216,
    TKFX_KEY_2048 = 0,
    TKFX_KEY_4096 = 1,
    TKFX_KEY_LONG = 2
};

typedef enum { TKFX_HEADER = 0, TKFX_PAYLOAD = 1, TKFX_SIGNATURE = 2 } tkfx_segment_t;

extern const uint8_t tkfx_n_k2048[256];
extern const uint8_t tkfx_n_k4096[512];
extern const uint8_t tkfx_n_attacker[256];

extern const char tkfx_issuer[];
extern const char tkfx_audience[];
extern const char tkfx_email[];
extern const char tkfx_client_id[];
extern const char tkfx_kid_2048[];
extern const char tkfx_kid_4096[];
extern const char tkfx_kid_long[];

const char *tkfx_text(tkfx_token_t id);

core_str_t tkfx_token(tkfx_token_t id);

keywire_store_t *tkfx_keys(void);

bool tkfx_put_key(size_t at, const char *kid, const uint8_t *n, size_t n_len);

const tokencheck_config_t *tkfx_config(void);

tokencheck_verdict_t tkfx_check(core_str_t token, int64_t now_utc);

tokencheck_verdict_t tkfx_check_at(tkfx_token_t id, int64_t now_utc);

tokencheck_verdict_t tkfx_check_id(tkfx_token_t id);

tokencheck_verdict_t tkfx_check_edit(void);

const tokencheck_result_t *tkfx_result(void);

uint8_t *tkfx_scratch(void);

bool tkfx_scratch_wiped(void);

bool tkfx_canaries_intact(void);

void tkfx_begin(tkfx_token_t id);

core_str_t tkfx_edited(void);

core_str_t tkfx_segment(tkfx_token_t id, tkfx_segment_t segment);

void tkfx_append(core_str_t text);

void tkfx_set_byte(size_t at, char c);

void tkfx_truncate(size_t len);

void tkfx_replace(tkfx_segment_t segment, core_str_t text);

void tkfx_replace_raw(tkfx_segment_t segment, const uint8_t *raw, size_t len);

void tkfx_build(const char *header, const char *payload, const uint8_t *sig, size_t sig_len);

core_str_t tkfx_view(const char *text);
#endif
