#ifndef LIB_VIEW_ARGPICK_ARGPICK_H
#define LIB_VIEW_ARGPICK_ARGPICK_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/args/args.h"

enum {
    ARGPICK_UUID_BYTES = 16,
    ARGPICK_UUID_TEXT = 36,
    ARGPICK_ACCOUNT_TEXT_MAX = 20,
    ARGPICK_SMALL_ID_DIGITS = 3,
    ARGPICK_CATEGORY_DIGITS = 10,
    ARGPICK_WHOLE_DIGITS = 9,
    ARGPICK_CONFIDENCE_DIGITS = 19,
    ARGPICK_KEY_ID_DIGITS = 9,
    ARGPICK_UNIT_DIGITS = 9,
    ARGPICK_RATE_MOST = 2500
};

static const uint64_t ARGPICK_CATEGORY_KEY = 4294967296u;

typedef struct args_ref {
    uint64_t number;
    core_str_t name;
    uint8_t by_name;
    uint8_t reserved[7];
} args_ref;

typedef struct argpick_choice {
    const args_keys *words;
    const char *closing;
    uint8_t choice;
    uint8_t reserved[7];
} argpick_choice;

typedef struct argpick_pair {
    core_str_t key;
    int64_t amount;
    uint32_t number;
    uint8_t index;
    uint8_t reserved[3];
} argpick_pair;

typedef struct argpick_map {
    const args_keys *keys;
    const char *amount_text;
    const char *rate_text;
    const argpick_pair *pairs;
    uint32_t used;
    uint8_t rates_from;
    uint8_t reserved[3];
} argpick_map;

typedef struct argpick_ids {
    uint32_t least;
    uint32_t most;
    const uint32_t *ids;
    uint32_t used;
    uint8_t reserved[4];
} argpick_ids;

typedef struct argpick_walk {
    const args_keys *keys;
    const char *record_text;
    const json_value_t *record;
    uint32_t least;
    uint32_t most;
    uint32_t next;
    uint32_t count;
} argpick_walk;

typedef struct argpick_list {
    const args_keys *words;
    const uint8_t *chosen;
    uint32_t most;
    uint32_t used;
    uint8_t distinct;
    uint8_t reserved[7];
} argpick_list;

args_rc argpick_shift_person(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_labour_person(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_payee(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_category(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_account(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_close_account(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_device(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_position(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_brand(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_series(args_reader *reader, const args_field *field, args_ref *value);
args_rc argpick_folded_word(args_reader *reader, const args_field *field, argpick_choice *value);
args_rc argpick_ascii_word(args_reader *reader, const args_field *field, argpick_choice *value);
args_rc argpick_exact_word(args_reader *reader, const args_field *field, argpick_choice *value);
args_rc argpick_pieces(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_amounts(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_figures(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_confidence(args_reader *reader, const args_field *field, argpick_map *value);
args_rc argpick_distinct_ids(args_reader *reader, const args_field *field, argpick_ids *value);
args_rc argpick_records(args_reader *reader, const args_field *field, argpick_walk *value);
args_rc argpick_names(args_reader *reader, const args_field *field, argpick_list *value);

#endif
