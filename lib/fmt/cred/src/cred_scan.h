#ifndef LIB_FMT_CRED_SRC_CRED_SCAN_H
#define LIB_FMT_CRED_SRC_CRED_SCAN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/src/cred_internal.h"

enum { CRED_SIGHTS = 2, CRED_SEEN_MAX = 0xFF };

typedef enum cred_key_match { CRED_KEY_DIFFERENT, CRED_KEY_PLAIN, CRED_KEY_ESCAPED } cred_key_match;

typedef enum cred_value_type { CRED_VALUE_OTHER, CRED_VALUE_STRING, CRED_VALUE_NUMBER } cred_value_type;

typedef struct cred_sighting {
    uint32_t start[CRED_SIGHTS];
    uint32_t bytes[CRED_SIGHTS];
    uint8_t type[CRED_SIGHTS];
    uint8_t seen;
    uint8_t parents;
    bool escaped;
} cred_sighting;

typedef struct cred_ruleset {
    cred_rule rules[CRED_ALL_RULES];
    cred_sighting sightings[CRED_ALL_RULES];
    uint8_t count;
    uint8_t secrets;
    uint8_t plains;
} cred_ruleset;

typedef struct cred_piece {
    core_str_t text;
    uint16_t symbols;
    uint8_t offset[CRED_PLAIN_TEXT_MAX];
} cred_piece;

typedef struct cred_run {
    uint64_t bytes;
    uint64_t digits;
    uint64_t hexes;
} cred_run;

cred_rc cred_rules_read(core_str_t rules, cred_ruleset *set);
cred_key_match cred_key_compare(core_str_t body, uint64_t offset, core_str_t name);
core_str_t cred_sight_text(core_str_t body, const cred_sighting *sighting, uint8_t which);

cred_rc cred_scan_body(core_str_t body, cred_ruleset *set);

cred_rc cred_judge_secrets(core_str_t body, const cred_ruleset *set, cred_captured *captured);
void cred_judge_plains(core_str_t body, const cred_ruleset *set, cred_captured *captured);
unsigned char cred_decoded_symbol(core_str_t text, uint64_t offset, uint64_t *used);
uint64_t cred_echo_minimum(core_str_t secret);
bool cred_piece_read(cred_piece *piece, core_str_t returned);
bool cred_piece_shares(const cred_piece *piece, core_str_t secret);
bool cred_piece_holds(const cred_piece *piece, core_str_t full, core_str_t secret);
bool cred_holds_secret(core_str_t body, const cred_ruleset *set, core_str_t full, core_str_t returned);

#endif
