#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/argpick/argpick.h"

enum { ARENA_BYTES = 262144, TEXT_BYTES = 8192, RAW_MAX = 4096, TAIL_BYTES = 6 * RAW_MAX + 64, HEADER_BYTES = 2,
       MODES = 3, WALK_ROUNDS = 5000 };

typedef enum fuzz_kind { FUZZ_REF = 0, FUZZ_CHOICE, FUZZ_MAP, FUZZ_IDS, FUZZ_LIST, FUZZ_WALK } fuzz_kind;

typedef struct fuzz_reader {
    args_rc (*ref)(args_reader *reader, const args_field *field, args_ref *value);
    args_rc (*choice)(args_reader *reader, const args_field *field, argpick_choice *value);
    args_rc (*map)(args_reader *reader, const args_field *field, argpick_map *value);
    args_rc (*ids)(args_reader *reader, const args_field *field, argpick_ids *value);
    args_rc (*list)(args_reader *reader, const args_field *field, argpick_list *value);
    args_rc (*walk)(args_reader *reader, const args_field *field, argpick_walk *value);
} fuzz_reader;

typedef struct fuzz_rule {
    fuzz_kind kind;
    fuzz_reader read;
    args_field field;
    const void *setup;
} fuzz_rule;

typedef union fuzz_value {
    args_ref ref;
    argpick_choice choice;
    argpick_map map;
    argpick_ids ids;
    argpick_list list;
    argpick_walk walk;
} fuzz_value;

static const char *const status_words[] = {"open", "idea", "reported", "in_progress", "withdrawn"};
static const args_keys status_keys = {.names = status_words, .count = 5};
static const char *const system_words[] = {"pos", "access", "website", "viva"};
static const args_keys system_keys = {.names = system_words, .count = 4, .echo = ARGS_ECHO_RAW, .before = "named \"",
                                      .after = "\"; the names are "};
static const argpick_choice status_choice = {.words = &status_keys};
static const argpick_choice system_choice = {.words = &system_keys, .closing = "."};
static const char *const denominations[] = {"500", "200", "100", "50", "20", "10", "5", "2", "1"};
static const args_keys pieces_keys = {.names = denominations, .count = 9};
static const char *const amount_words[] = {"reason", "line:", "cash:", "invoice:", "request:"};
static const args_keys amount_keys = {.names = amount_words, .count = 5};
static const char *const vat_words[] = {"group_a", "vat", "rate_a", "rate_b"};
static const args_keys vat_keys = {.names = vat_words, .count = 4, .echo = ARGS_ECHO_QUESTION, .before = "figures.",
                                   .after = ": not part."};
static const char *const field_words[] = {"iban", "net", "bic"};
static const args_keys field_keys = {.names = field_words, .count = 3, .echo = ARGS_ECHO_QUESTION, .before = "c: ",
                                     .after = " is not a field."};
static const argpick_map pieces_map = {.keys = &pieces_keys};
static const argpick_map amounts_map = {.keys = &amount_keys};
static const argpick_map vat_map = {.keys = &vat_keys, .amount_text = ": amount.", .rate_text = ": rate.", .rates_from = 2};
static const argpick_map field_map = {.keys = &field_keys};
static const argpick_ids bank_ids = {.least = 1, .most = 16};
static const argpick_ids wide_ids = {.least = 0, .most = 4096};
static const argpick_list needs_list = {.words = &field_keys, .most = UINT32_MAX};
static const argpick_list review_list = {.words = &status_keys, .most = 5, .distinct = 1};
static const char *const line_words[] = {"amount", "seq", "name"};
static const args_keys line_keys = {.names = line_words, .count = 3, .echo = ARGS_ECHO_QUESTION,
                                    .before = "unknown argument: ", .after = "."};
static const argpick_walk lines_walk = {.keys = &line_keys, .least = 1, .most = 50};
static const argpick_walk shifts_walk = {.keys = &line_keys, .record_text = " must be an object", .most = 12};

static const fuzz_rule rules[] = {
    {FUZZ_REF, {.ref = argpick_shift_person}, {.name = "v", .wrong = "w", .low = 1, .high = 4294967295}, NULL},
    {FUZZ_REF, {.ref = argpick_labour_person}, {.name = "v", .missing = "m", .wrong = "w", .bad = "b", .low = 1,
                                                .high = 4294967295}, NULL},
    {FUZZ_REF, {.ref = argpick_payee}, {.name = "v", .wrong = "w", .bad = "b", .low = 1, .high = 1000000000}, NULL},
    {FUZZ_REF, {.ref = argpick_category}, {.name = "v", .missing = "m", .wrong = "w"}, NULL},
    {FUZZ_REF, {.ref = argpick_account}, {.name = "v", .wrong = "w", .low = 1, .high = 16}, NULL},
    {FUZZ_REF, {.ref = argpick_account}, {.name = "v", .wrong = "w", .bad = "b", .low = INT64_MIN, .high = INT64_MAX},
     NULL},
    {FUZZ_REF, {.ref = argpick_close_account}, {.name = "v", .wrong = "w", .low = 1, .high = 16}, NULL},
    {FUZZ_REF, {.ref = argpick_device}, {.name = "v", .wrong = "w", .bad = "b", .low = 1, .high = 8}, NULL},
    {FUZZ_REF, {.ref = argpick_position}, {.name = "v", .wrong = "w", .bad = "b"}, NULL},
    {FUZZ_REF, {.ref = argpick_brand}, {.name = "v", .wrong = "w"}, NULL},
    {FUZZ_REF, {.ref = argpick_series}, {.name = "v", .wrong = "w"}, NULL},
    {FUZZ_CHOICE, {.choice = argpick_folded_word}, {.name = "v", .wrong = "w", .bad = "b"}, &status_choice},
    {FUZZ_CHOICE, {.choice = argpick_ascii_word}, {.name = "v", .wrong = "w"}, &system_choice},
    {FUZZ_CHOICE, {.choice = argpick_exact_word}, {.name = "v", .wrong = "w"}, &status_choice},
    {FUZZ_MAP, {.map = argpick_pieces}, {.name = "v", .wrong = "w", .low = 0, .high = 9999}, &pieces_map},
    {FUZZ_MAP, {.map = argpick_amounts}, {.name = "v", .wrong = "w", .bad = "b", .low = 1, .high = 100000000},
     &amounts_map},
    {FUZZ_MAP, {.map = argpick_figures}, {.name = "v", .wrong = "w", .low = -10000000000, .high = 10000000000},
     &vat_map},
    {FUZZ_MAP, {.map = argpick_confidence}, {.name = "v", .wrong = "w", .low = 0, .high = 100}, &field_map},
    {FUZZ_IDS, {.ids = argpick_distinct_ids}, {.name = "v", .wrong = "w", .low = 1, .high = 999999999}, &bank_ids},
    {FUZZ_IDS, {.ids = argpick_distinct_ids}, {.name = "v", .wrong = "w", .bad = "b", .low = 0, .high = INT64_MAX},
     &wide_ids},
    {FUZZ_LIST, {.list = argpick_names}, {.name = "v", .wrong = "w"}, &needs_list},
    {FUZZ_LIST, {.list = argpick_names}, {.name = "v", .wrong = "w", .bad = "b"}, &review_list},
    {FUZZ_WALK, {.walk = argpick_records}, {.name = "v", .missing = "m", .wrong = "w"}, &lines_walk},
    {FUZZ_WALK, {.walk = argpick_records}, {.name = "v", .wrong = "w", .bad = "b"}, &shifts_walk},
};

enum { RULES = sizeof rules / sizeof rules[0] };

static _Alignas(64) unsigned char arena_storage[ARENA_BYTES];
static char text_storage[TEXT_BYTES];
static char tail_storage[TAIL_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool in_arena(const void *pointer, size_t bytes) {
    uintptr_t start = (uintptr_t)arena_storage;
    uintptr_t place = (uintptr_t)pointer;
    if (bytes == 0) return true;
    return pointer != NULL && place >= start && bytes <= ARENA_BYTES && place - start <= ARENA_BYTES - bytes;
}

static bool same(core_str_t text, const char *literal) {
    return literal != NULL && core_str_eq(text, core_str_from_cstr(literal));
}

static bool starts_and_ends(core_str_t text, const char *head, const char *tail) {
    size_t head_length = strlen(head), tail_length = strlen(tail);
    if (text.len < head_length + tail_length) return false;
    return memcmp(text.ptr, head, head_length) == 0 && memcmp(text.ptr + text.len - tail_length, tail, tail_length) == 0;
}

static bool table_text(core_str_t text, const fuzz_rule *rule) {
    const argpick_map *map = rule->setup;
    if (rule->setup == &system_choice) return starts_and_ends(text, "named \"", ".");
    if (rule->setup == &vat_map) return starts_and_ends(text, "figures.", map->keys->after) ||
                                        starts_and_ends(text, "figures.", ": amount.") ||
                                        starts_and_ends(text, "figures.", ": rate.");
    if (rule->setup == &field_map || rule->setup == &needs_list) return starts_and_ends(text, "c: ", " is not a field.");
    if (rule->setup == &lines_walk) return starts_and_ends(text, "unknown argument: v[", ".");
    if (rule->setup == &shifts_walk) return starts_and_ends(text, "v[", "] must be an object");
    return false;
}

static void check_text(const fuzz_rule *rule, core_str_t text) {
    const args_field *field = &rule->field;
    if (same(text, field->missing) || same(text, field->bad) || same(text, field->wrong)) return;
    require(table_text(text, rule));
}

static void check_number(const fuzz_rule *rule, const args_ref *ref) {
    require(ref->number <= UINT32_MAX && (int64_t)ref->number >= rule->field.low);
    require((int64_t)ref->number <= rule->field.high);
}

static void check_ref(const fuzz_rule *rule, const args_ref *ref) {
    require(ref->by_name <= 1 && in_arena(ref->name.ptr, ref->name.len));
    for (size_t index = 0; index < sizeof ref->reserved; index++) require(ref->reserved[index] == 0);
    if (rule->read.ref == argpick_category) {
        require(ref->by_name == 1 && ref->number < 2 * ARGPICK_CATEGORY_KEY);
        return;
    }
    require(ref->by_name == 0 || ref->number == 0);
    if (ref->by_name == 1) return;
    if (ref->name.len > 0) require(ref->name.len == ARGPICK_UUID_BYTES && ref->number == 0);
    else check_number(rule, ref);
}

static bool amount_fits(const fuzz_rule *rule, const argpick_pair *pair) {
    const argpick_map *map = rule->setup;
    if (map == &vat_map && pair->index >= map->rates_from) return pair->amount >= 0 && pair->amount <= ARGPICK_RATE_MOST;
    return pair->amount >= rule->field.low && pair->amount <= rule->field.high;
}

static void check_map(const fuzz_rule *rule, const args_reader *reader, const argpick_map *map) {
    require(map->used == json_len(args_value(reader, "v")));
    require(in_arena(map->pairs, map->used * sizeof map->pairs[0]));
    for (uint32_t index = 0; index < map->used; index++) {
        const argpick_pair *pair = &map->pairs[index];
        require(in_arena(pair->key.ptr, pair->key.len) && pair->index < map->keys->count);
        require(amount_fits(rule, pair));
    }
}

static void check_ids(const fuzz_rule *rule, const argpick_ids *ids) {
    require(ids->used >= ids->least && ids->used <= ids->most);
    require(in_arena(ids->ids, ids->used * sizeof ids->ids[0]));
    for (uint32_t index = 0; index < ids->used; index++) {
        require(ids->ids[index] >= rule->field.low && ids->ids[index] <= rule->field.high);
        for (uint32_t earlier = 0; earlier < index; earlier++) require(ids->ids[earlier] != ids->ids[index]);
    }
}

static void check_list(const argpick_list *list) {
    require(list->used <= list->most && in_arena(list->chosen, list->used));
    for (uint32_t index = 0; index < list->used; index++) {
        require(list->chosen[index] < list->words->count);
        for (uint32_t earlier = 0; list->distinct != 0 && earlier < index; earlier++) {
            require(list->chosen[earlier] != list->chosen[index]);
        }
    }
}

static args_rc walk_all(const fuzz_rule *rule, args_reader *reader, argpick_walk *walk) {
    args_rc result = ARGS_GIVEN;
    for (uint32_t round = 0; round < WALK_ROUNDS; round++) {
        result = rule->read.walk(reader, &rule->field, walk);
        if (result != ARGS_GIVEN || walk->record == NULL) return result;
        require(in_arena(walk->record, 1) && json_type(walk->record) == JSON_OBJECT);
        require(walk->next <= walk->count && walk->count <= walk->most && walk->count >= walk->least);
    }
    return result;
}

static args_rc call(const fuzz_rule *rule, args_reader *reader, fuzz_value *value) {
    switch (rule->kind) {
    case FUZZ_REF: return rule->read.ref(reader, &rule->field, &value->ref);
    case FUZZ_CHOICE: return rule->read.choice(reader, &rule->field, &value->choice);
    case FUZZ_MAP: return rule->read.map(reader, &rule->field, &value->map);
    case FUZZ_IDS: return rule->read.ids(reader, &rule->field, &value->ids);
    case FUZZ_LIST: return rule->read.list(reader, &rule->field, &value->list);
    default: return walk_all(rule, reader, &value->walk);
    }
}

static void prepare(const fuzz_rule *rule, fuzz_value *value) {
    memset(value, 0, sizeof *value);
    switch (rule->kind) {
    case FUZZ_CHOICE: value->choice = *(const argpick_choice *)rule->setup; break;
    case FUZZ_MAP: value->map = *(const argpick_map *)rule->setup; break;
    case FUZZ_IDS: value->ids = *(const argpick_ids *)rule->setup; break;
    case FUZZ_LIST: value->list = *(const argpick_list *)rule->setup; break;
    case FUZZ_WALK: value->walk = *(const argpick_walk *)rule->setup; break;
    default: break;
    }
}

static void check_given(const fuzz_rule *rule, const args_reader *reader, const fuzz_value *value) {
    switch (rule->kind) {
    case FUZZ_REF: check_ref(rule, &value->ref); break;
    case FUZZ_CHOICE: require(value->choice.choice < value->choice.words->count); break;
    case FUZZ_MAP: check_map(rule, reader, &value->map); break;
    case FUZZ_IDS: check_ids(rule, &value->ids); break;
    case FUZZ_LIST: check_list(&value->list); break;
    default: require(value->walk.record == NULL && value->walk.next == value->walk.count); break;
    }
}

static void check_rule(const fuzz_rule *rule, core_str_t tail) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    fuzz_value value;
    args_rc result;
    require(core_arena_init(&arena, arena_storage, sizeof arena_storage));
    require(core_buf_init(&text, text_storage, sizeof text_storage));
    if (!args_open(&reader, &arena, tail, &text)) return;
    prepare(rule, &value);
    result = call(rule, &reader, &value);
    require(result == ARGS_GIVEN || result == ARGS_ABSENT || result == ARGS_FAILED);
    require((result == ARGS_FAILED) == args_failing(&reader));
    if (result == ARGS_FAILED) check_text(rule, core_buf_str(&text));
    if (result != ARGS_FAILED) require(core_buf_len(&text) == 0);
    if (result == ARGS_GIVEN) check_given(rule, &reader, &value);
}

static size_t put_escaped(char *target, uint8_t byte) {
    static const char hex[] = "0123456789abcdef";
    if (byte == '"' || byte == '\\') {
        target[0] = '\\';
        target[1] = (char)byte;
        return 2;
    }
    if (byte >= 0x20 && byte != 0x7F) {
        target[0] = (char)byte;
        return 1;
    }
    memcpy(target, "\\u00", 4);
    target[4] = hex[byte >> 4];
    target[5] = hex[byte & 0x0F];
    return 6;
}

static core_str_t member_tail(const uint8_t *raw, size_t size, bool as_string) {
    size_t used = 5;
    memcpy(tail_storage, "{\"v\":", 5);
    if (as_string) tail_storage[used++] = '"';
    for (size_t index = 0; index < size && index < RAW_MAX; index++) {
        if (as_string) used += put_escaped(tail_storage + used, raw[index]);
        else tail_storage[used++] = (char)raw[index];
    }
    if (as_string) tail_storage[used++] = '"';
    tail_storage[used++] = '}';
    return (core_str_t){tail_storage, used};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const fuzz_rule *rule;
    const uint8_t *raw;
    size_t raw_size;
    if (size < HEADER_BYTES) return 0;
    raw = data + HEADER_BYTES;
    raw_size = size - HEADER_BYTES;
    rule = &rules[data[0] % RULES];
    switch (data[1] % MODES) {
    case 0: check_rule(rule, member_tail(raw, raw_size, true)); break;
    case 1: check_rule(rule, member_tail(raw, raw_size, false)); break;
    default: check_rule(rule, (core_str_t){(const char *)raw, raw_size}); break;
    }
    return 0;
}
