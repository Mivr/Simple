#include "lib/view/argpick/src/argpick_internal.h"

typedef struct list_walk {
    args_reader *reader;
    const args_field *field;
    argpick_list *list;
    const json_value_t *array;
} list_walk;

static bool word_at(const list_walk *walk, size_t index, uint8_t *found) {
    core_str_t text = {NULL, 0};
    return json_get_str(json_at(walk->array, index), &text) &&
           argpick_find(walk->list->words, text, argpick_exact, found);
}

static bool named_before(const list_walk *walk, size_t index, uint8_t found) {
    uint8_t earlier = 0;
    for (size_t position = 0; position < index; position++) {
        if (word_at(walk, position, &earlier) && earlier == found) return true;
    }
    return false;
}

static bool refused(const list_walk *walk) {
    (void)argpick_refuse(walk->reader, walk->field);
    return false;
}

static bool name_valid(const list_walk *walk, size_t index) {
    core_str_t text = {NULL, 0};
    uint8_t found = 0;
    if (!json_get_str(json_at(walk->array, index), &text)) return refused(walk);
    if (!argpick_find(walk->list->words, text, argpick_exact, &found)) {
        argpick_tell_unknown(walk->reader, walk->field, walk->list->words, text);
        return false;
    }
    return walk->list->distinct == 0 || !named_before(walk, index, found) || refused(walk);
}

static args_rc keep_names(const list_walk *walk) {
    size_t count = json_len(walk->array);
    uint8_t *chosen = NULL;
    for (size_t index = 0; index < count; index++) {
        if (!name_valid(walk, index)) return ARGS_FAILED;
    }
    chosen = argpick_room(walk->reader, count, 1, 1);
    if (count > 0 && chosen == NULL) return argpick_broken(walk->reader);
    for (size_t index = 0; index < count; index++) (void)word_at(walk, index, &chosen[index]);
    walk->list->chosen = chosen;
    walk->list->used = (uint32_t)count;
    return ARGS_GIVEN;
}

args_rc argpick_names(args_reader *reader, const args_field *field, argpick_list *value) {
    const json_value_t *member = NULL;
    args_rc presence = ARGS_FAILED;
    if (value != NULL && value->words == NULL) return argpick_broken(reader);
    presence = argpick_member(reader, field, value, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (json_type(member) != JSON_ARRAY) return argpick_wrong(reader, field);
    if (json_len(member) > value->most) return argpick_refuse(reader, field);
    return keep_names(&(list_walk){reader, field, value, member});
}
