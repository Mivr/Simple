#include <string.h>

#include "lib/view/argpick/src/argpick_internal.h"

typedef bool (*pair_key)(const argpick_map *map, core_str_t key, argpick_pair *pair);
typedef bool (*pair_value)(const argpick_map *map, const json_value_t *member, const args_field *field,
                           argpick_pair *pair);

typedef struct map_rule {
    pair_key key;
    pair_value value;
    bool rated;
} map_rule;

typedef struct map_walk {
    args_reader *reader;
    const args_field *field;
    argpick_map *map;
    const json_value_t *object;
} map_walk;

static void refuse_value(const map_walk *walk, const map_rule *rule, const argpick_pair *pair) {
    const argpick_map *map = walk->map;
    const char *after = rule->rated && pair->index >= map->rates_from ? map->rate_text : map->amount_text;
    if (after == NULL) {
        (void)argpick_refuse(walk->reader, walk->field);
        return;
    }
    argpick_tell(walk->reader, map->keys, pair->key, after);
}

static bool read_pair(const map_walk *walk, const map_rule *rule, size_t index, argpick_pair *pair) {
    core_str_t key = json_key_at(walk->object, index);
    *pair = (argpick_pair){.key = key};
    if (!rule->key(walk->map, key, pair)) {
        argpick_tell_unknown(walk->reader, walk->field, walk->map->keys, key);
        return false;
    }
    if (rule->value(walk->map, json_at(walk->object, index), walk->field, pair)) return true;
    refuse_value(walk, rule, pair);
    return false;
}

static args_rc keep_pairs(const map_walk *walk, const map_rule *rule) {
    size_t count = json_len(walk->object);
    argpick_pair scratch;
    argpick_pair *pairs = NULL;
    for (size_t index = 0; index < count; index++) {
        if (!read_pair(walk, rule, index, &scratch)) return ARGS_FAILED;
    }
    if (count > UINT32_MAX) return argpick_broken(walk->reader);
    pairs = argpick_room(walk->reader, count, sizeof *pairs, _Alignof(argpick_pair));
    if (count > 0 && pairs == NULL) return argpick_broken(walk->reader);
    for (size_t index = 0; index < count; index++) (void)read_pair(walk, rule, index, &pairs[index]);
    walk->map->pairs = pairs;
    walk->map->used = (uint32_t)count;
    return ARGS_GIVEN;
}

static args_rc walk_map(args_reader *reader, const args_field *field, argpick_map *value, const map_rule *rule) {
    const json_value_t *member = NULL;
    args_rc presence = ARGS_FAILED;
    if (value != NULL && value->keys == NULL) return argpick_broken(reader);
    presence = argpick_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_type(member) != JSON_OBJECT) return argpick_wrong(reader, field);
    return keep_pairs(&(map_walk){reader, field, value, member}, rule);
}

static bool exact_key(const argpick_map *map, core_str_t key, argpick_pair *pair) {
    return argpick_find(map->keys, key, argpick_exact, &pair->index);
}

static bool ends_with_colon(core_str_t word) {
    return word.len > 0 && word.ptr[word.len - 1u] == ':';
}

static bool id_after(core_str_t key, size_t prefix, argpick_pair *pair) {
    core_str_t rest = {key.ptr + prefix, key.len - prefix};
    uint64_t number = 0;
    if (rest.ptr[0] == '0' || !argpick_digits(rest, ARGPICK_KEY_ID_DIGITS, UINT64_MAX, &number)) return false;
    pair->number = (uint32_t)number;
    return true;
}

static int amount_word(core_str_t key, const char *word, argpick_pair *pair) {
    core_str_t own = core_str_from_cstr(word);
    if (!ends_with_colon(own)) return core_str_eq(key, own) ? 1 : 0;
    if (key.len <= own.len || !core_str_starts_with(key, own)) return 0;
    return id_after(key, own.len, pair) ? 1 : -1;
}

static bool amount_key(const argpick_map *map, core_str_t key, argpick_pair *pair) {
    const args_keys *keys = map->keys;
    for (uint8_t index = 0; keys->names != NULL && index < keys->count; index++) {
        int found = keys->names[index] == NULL ? 0 : amount_word(key, keys->names[index], pair);
        if (found == 0) continue;
        pair->index = index;
        return found > 0;
    }
    return false;
}

static bool pieces_value(const argpick_map *map, const json_value_t *member, const args_field *field,
                         argpick_pair *pair) {
    uint64_t number = 0;
    (void)map;
    if (!argpick_whole(member, ARGPICK_WHOLE_DIGITS, &number) || !argpick_fits(number, field)) return false;
    pair->amount = (int64_t)number;
    return true;
}

static bool confidence_value(const argpick_map *map, const json_value_t *member, const args_field *field,
                             argpick_pair *pair) {
    uint64_t number = 0;
    (void)map;
    if (!argpick_whole(member, ARGPICK_CONFIDENCE_DIGITS, &number) || !argpick_fits(number, field)) return false;
    pair->amount = (int64_t)number;
    return true;
}

static bool cents_value(const argpick_map *map, const json_value_t *member, const args_field *field,
                        argpick_pair *pair) {
    int64_t cents = 0;
    (void)map;
    if (!argpick_cents(member, &cents) || !argpick_fits_signed(cents, field)) return false;
    pair->amount = cents;
    return true;
}

static bool figure_value(const argpick_map *map, const json_value_t *member, const args_field *field,
                         argpick_pair *pair) {
    if (pair->index < map->rates_from) return cents_value(map, member, field, pair);
    return argpick_rate(member, &pair->amount);
}

args_rc argpick_pieces(args_reader *reader, const args_field *field, argpick_map *value) {
    static const map_rule rule = {exact_key, pieces_value, false};
    return walk_map(reader, field, value, &rule);
}

args_rc argpick_amounts(args_reader *reader, const args_field *field, argpick_map *value) {
    static const map_rule rule = {amount_key, cents_value, false};
    return walk_map(reader, field, value, &rule);
}

args_rc argpick_figures(args_reader *reader, const args_field *field, argpick_map *value) {
    static const map_rule rule = {exact_key, figure_value, true};
    return walk_map(reader, field, value, &rule);
}

args_rc argpick_confidence(args_reader *reader, const args_field *field, argpick_map *value) {
    static const map_rule rule = {exact_key, confidence_value, false};
    return walk_map(reader, field, value, &rule);
}
