#ifndef LIB_EDGE_TOKENCHECK_TESTS_EDGEFX_H
#define LIB_EDGE_TOKENCHECK_TESTS_EDGEFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/edge/tokencheck/tests/edgefx_tokens.h"
#include "lib/edge/tokencheck/tokencheck.h"

enum {
    EDGEFX_NBF = 1764964800,
    EDGEFX_EXP = EDGEFX_NBF + 600,
    EDGEFX_NOW = EDGEFX_NBF + 200,
    EDGEFX_FETCHED = EDGEFX_NBF - 1800,
    EDGEFX_AGE = EDGEFX_NOW - EDGEFX_FETCHED,
    EDGEFX_CANARY = 0x5A,
    EDGEFX_CANARY_BYTES = 64,
    EDGEFX_EDIT_ROOM = 9216,
    EDGEFX_KEY_2048 = 0,
    EDGEFX_KEY_4096 = 1,
    EDGEFX_KEY_LONG = 2,
    EDGEFX_KEY_COUNT = 3
};

typedef enum edgefx_segment_t { EDGEFX_HEADER = 0, EDGEFX_PAYLOAD = 1, EDGEFX_SIGNATURE = 2 } edgefx_segment_t;

extern const uint8_t edgefx_n_k2048[256];
extern const uint8_t edgefx_n_k4096[512];
extern const uint8_t edgefx_n_attacker[256];

extern const char edgefx_issuer[];
extern const char edgefx_issuer_host[];
extern const char edgefx_audience[];
extern const char edgefx_email[];
extern const char edgefx_client_id[];
extern const char edgefx_kid_2048[];
extern const char edgefx_kid_4096[];
extern const char edgefx_kid_long[];

core_str_t edgefx_view(const char *text);

const char *edgefx_text(edgefx_token_t token);

core_str_t edgefx_token(edgefx_token_t token);

void edgefx_fill_store(signin_store *keys);

signin_store *edgefx_keys(void);

bool edgefx_put_key(size_t index, const char *kid, const uint8_t *modulus, size_t modulus_len);

const edgetoken_config_t *edgefx_config(void);

edgetoken_verdict_t edgefx_check(core_str_t token, int64_t now_utc);

edgetoken_verdict_t edgefx_check_at(edgefx_token_t token, int64_t now_utc);

edgetoken_verdict_t edgefx_check_id(edgefx_token_t token);

edgetoken_verdict_t edgefx_check_edit(void);

const edgetoken_result_t *edgefx_result(void);

uint8_t *edgefx_scratch(void);

bool edgefx_scratch_wiped(void);

bool edgefx_canaries_intact(void);

bool edgefx_all_bytes(const void *bytes, size_t len, uint8_t value);

void edgefx_begin(edgefx_token_t token);

core_str_t edgefx_edited(void);

core_str_t edgefx_segment(edgefx_token_t token, edgefx_segment_t segment);

void edgefx_append(core_str_t text);

void edgefx_set_byte(size_t index, char byte);

void edgefx_truncate(size_t len);

void edgefx_replace(edgefx_segment_t segment, core_str_t text);

void edgefx_replace_raw(edgefx_segment_t segment, const uint8_t *raw, size_t len);
#endif
