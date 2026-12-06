#include "lib/fmt/mcp/src/internal.h"

enum { NAME_SEPARATOR_BYTES = 2, GROUP_FRAME_BYTES = 4 };

typedef struct merge_t {
    const mcp_family_t *family;
    const json_value_t *const *schemas;
    json_writer_t *writer;
    core_arena_t *arena;
    mcpi_frame_t *frames;
    size_t text_cap;
    const json_value_t **uses;
} merge_t;

typedef enum merge_rule_t { MERGE_COPY = 0, MERGE_DESCRIPTION, MERGE_ENUM, MERGE_LOWEST, MERGE_HIGHEST, MERGE_DEFAULT } merge_rule_t;

static const char k_action_description[] = "What to do: one of the actions in the tool description.";

static merge_rule_t rule_of(core_str_t key) {
    static const char *const names[] = {"description", "enum", "minimum", "maximum", "default"};
    static const merge_rule_t rules[] = {MERGE_DESCRIPTION, MERGE_ENUM, MERGE_LOWEST, MERGE_HIGHEST, MERGE_DEFAULT};
    for (size_t index = 0; index < sizeof rules / sizeof rules[0]; index++) {
        if (core_str_eq(key, mcpi_s(names[index]))) {
            return rules[index];
        }
    }
    return MERGE_COPY;
}

static const json_value_t *property_of(const json_value_t *schema, core_str_t key) {
    return json_obj_get(json_obj_get(schema, mcpi_s("properties")), key);
}

static bool used_earlier(const merge_t *merge, size_t action, core_str_t key) {
    for (size_t earlier = 0; earlier < action; earlier++) {
        if (property_of(merge->schemas[earlier], key) != NULL) {
            return true;
        }
    }
    return false;
}

static size_t collect_uses(merge_t *merge, core_str_t key) {
    size_t count = 0;
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        merge->uses[action] = property_of(merge->schemas[action], key);
        count += merge->uses[action] != NULL ? 1u : 0u;
    }
    return count;
}

static bool write_shape(json_writer_t *writer, mcpi_frame_t *frames, const json_value_t *value) {
    if (json_type(value) != JSON_OBJECT) {
        return mcpi_emit_value(writer, frames, value);
    }
    json_w_begin_object(writer);
    for (size_t index = 0; index < json_len(value); index++) {
        core_str_t key = json_key_at(value, index);
        if (rule_of(key) != MERGE_COPY) {
            continue;
        }
        json_w_key(writer, key);
        if (!mcpi_emit_value(writer, frames, json_at(value, index))) {
            return false;
        }
    }
    json_w_end_object(writer);
    return json_w_done(writer);
}

static bool shape_text(const merge_t *merge, const json_value_t *value, core_str_t *text) {
    char *storage = core_arena_alloc(merge->arena, merge->text_cap + 1u, 1);
    core_buf_t buffer;
    json_writer_t writer;
    if (storage == NULL || !core_buf_init(&buffer, storage, merge->text_cap + 1u) || !json_w_init(&writer, &buffer)) {
        return false;
    }
    if (!write_shape(&writer, merge->frames, value)) {
        return false;
    }
    *text = core_buf_str(&buffer);
    return true;
}

static bool same_shape(const merge_t *merge, const json_value_t *left, const json_value_t *right) {
    size_t mark = core_arena_mark(merge->arena);
    core_str_t left_text = {NULL, 0};
    core_str_t right_text = {NULL, 0};
    bool same = shape_text(merge, left, &left_text) && shape_text(merge, right, &right_text) &&
                core_str_eq(left_text, right_text);
    return core_arena_reset_to(merge->arena, mark) && same;
}

static bool same_value(const merge_t *merge, const json_value_t *left, const json_value_t *right) {
    size_t mark = core_arena_mark(merge->arena);
    core_str_t left_text = {NULL, 0};
    core_str_t right_text = {NULL, 0};
    bool same = mcpi_text_of(merge->arena, merge->frames, left, merge->text_cap, &left_text) &&
                mcpi_text_of(merge->arena, merge->frames, right, merge->text_cap, &right_text) &&
                core_str_eq(left_text, right_text);
    return core_arena_reset_to(merge->arena, mark) && same;
}

static const json_value_t *first_use(const merge_t *merge) {
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        if (merge->uses[action] != NULL) {
            return merge->uses[action];
        }
    }
    return NULL;
}

static bool shapes_agree(const merge_t *merge) {
    const json_value_t *first = first_use(merge);
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        if (merge->uses[action] != NULL && !same_shape(merge, first, merge->uses[action])) {
            return false;
        }
    }
    return true;
}

static core_str_t description_of(const json_value_t *use) {
    core_str_t text = {NULL, 0};
    return json_get_str(json_obj_get(use, mcpi_s("description")), &text) ? text : (core_str_t){"", 0};
}

static bool group_seen(const merge_t *merge, size_t action) {
    core_str_t text = description_of(merge->uses[action]);
    for (size_t earlier = 0; earlier < action; earlier++) {
        if (merge->uses[earlier] != NULL && core_str_eq(description_of(merge->uses[earlier]), text)) {
            return true;
        }
    }
    return false;
}

static void put_separator(core_buf_t *text) {
    core_str_t sofar = core_buf_str(text);
    if (sofar.len == 0) {
        return;
    }
    core_buf_put_str(text, mcpi_s(sofar.ptr[sofar.len - 1u] == '.' ? " " : "; "));
}

static void put_group(const merge_t *merge, size_t action, core_buf_t *text) {
    core_str_t description = description_of(merge->uses[action]);
    bool named = false;
    put_separator(text);
    for (size_t member = action; member < merge->family->n_actions; member++) {
        if (merge->uses[member] == NULL || !core_str_eq(description_of(merge->uses[member]), description)) {
            continue;
        }
        core_buf_put_str(text, mcpi_s(named ? ", " : ""));
        core_buf_put_str(text, merge->family->actions[member].name);
        named = true;
    }
    if (description.len == 0) {
        core_buf_put_char(text, '.');
        return;
    }
    core_buf_put_str(text, mcpi_s(": "));
    core_buf_put_str(text, description);
}

static size_t groups_bound(const merge_t *merge) {
    size_t bound = GROUP_FRAME_BYTES;
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        if (merge->uses[action] != NULL) {
            bound += merge->family->actions[action].name.len + NAME_SEPARATOR_BYTES + GROUP_FRAME_BYTES +
                     description_of(merge->uses[action]).len;
        }
    }
    return bound;
}

static bool write_description(const merge_t *merge) {
    size_t cap = groups_bound(merge);
    char *storage = core_arena_alloc(merge->arena, cap + 1u, 1);
    core_buf_t text;
    if (storage == NULL || !core_buf_init(&text, storage, cap + 1u)) {
        return false;
    }
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        if (merge->uses[action] != NULL && !group_seen(merge, action)) {
            put_group(merge, action, &text);
        }
    }
    mcpi_key_str(merge->writer, "description", core_buf_str(&text));
    return !core_buf_overflow(&text);
}

static bool value_seen(const merge_t *merge, size_t action, size_t index) {
    const json_value_t *value = json_at(json_obj_get(merge->uses[action], mcpi_s("enum")), index);
    for (size_t earlier = 0; earlier <= action; earlier++) {
        const json_value_t *values = json_obj_get(merge->uses[earlier], mcpi_s("enum"));
        size_t end = earlier == action ? index : json_len(values);
        for (size_t other = 0; merge->uses[earlier] != NULL && other < end; other++) {
            if (same_value(merge, json_at(values, other), value)) {
                return true;
            }
        }
    }
    return false;
}

static bool every_use_has(const merge_t *merge, core_str_t key, json_type_t type) {
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        const json_value_t *value = json_obj_get(merge->uses[action], key);
        if (merge->uses[action] != NULL && (value == NULL || (type != JSON_NONE && json_type(value) != type))) {
            return false;
        }
    }
    return true;
}

static bool write_enum(const merge_t *merge) {
    if (!every_use_has(merge, mcpi_s("enum"), JSON_ARRAY)) {
        return true;
    }
    mcpi_key(merge->writer, "enum");
    json_w_begin_array(merge->writer);
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        const json_value_t *values = json_obj_get(merge->uses[action], mcpi_s("enum"));
        for (size_t index = 0; merge->uses[action] != NULL && index < json_len(values); index++) {
            if (!value_seen(merge, action, index) &&
                !mcpi_emit_value(merge->writer, merge->frames, json_at(values, index))) {
                return false;
            }
        }
    }
    json_w_end_array(merge->writer);
    return json_w_ok(merge->writer);
}

static bool all_same_as_first(const merge_t *merge, core_str_t key) {
    const json_value_t *first = json_obj_get(first_use(merge), key);
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        if (merge->uses[action] != NULL && !same_value(merge, first, json_obj_get(merge->uses[action], key))) {
            return false;
        }
    }
    return true;
}

static bool integer_bound(const merge_t *merge, core_str_t key, bool highest, int64_t *bound) {
    bool any = false;
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        int64_t value = 0;
        if (merge->uses[action] == NULL) {
            continue;
        }
        if (!json_get_i64(json_obj_get(merge->uses[action], key), &value)) {
            return false;
        }
        *bound = !any || (highest ? value > *bound : value < *bound) ? value : *bound;
        any = true;
    }
    return any;
}

static bool write_kept(const merge_t *merge, core_str_t key, bool numeric, bool highest) {
    int64_t bound = 0;
    if (!every_use_has(merge, key, JSON_NONE)) {
        return true;
    }
    if (numeric && integer_bound(merge, key, highest, &bound)) {
        json_w_key(merge->writer, key);
        json_w_i64(merge->writer, bound);
        return json_w_ok(merge->writer);
    }
    if (!all_same_as_first(merge, key)) {
        return true;
    }
    json_w_key(merge->writer, key);
    return mcpi_emit_value(merge->writer, merge->frames, json_obj_get(first_use(merge), key));
}

static bool write_member(const merge_t *merge, core_str_t key, const json_value_t *value) {
    switch (rule_of(key)) {
    case MERGE_DESCRIPTION: return write_description(merge);
    case MERGE_ENUM: return write_enum(merge);
    case MERGE_LOWEST: return write_kept(merge, key, true, false);
    case MERGE_HIGHEST: return write_kept(merge, key, true, true);
    case MERGE_DEFAULT: return write_kept(merge, key, false, false);
    default: json_w_key(merge->writer, key); return mcpi_emit_value(merge->writer, merge->frames, value);
    }
}

static bool write_merged(const merge_t *merge) {
    const json_value_t *base = first_use(merge);
    if (json_type(base) != JSON_OBJECT) {
        return mcpi_emit_value(merge->writer, merge->frames, base);
    }
    json_w_begin_object(merge->writer);
    for (size_t index = 0; index < json_len(base); index++) {
        if (!write_member(merge, json_key_at(base, index), json_at(base, index))) {
            return false;
        }
    }
    if (json_obj_get(base, mcpi_s("description")) == NULL && !write_description(merge)) {
        return false;
    }
    json_w_end_object(merge->writer);
    return json_w_ok(merge->writer);
}

static bool write_property(merge_t *merge, core_str_t key) {
    if (collect_uses(merge, key) == 0 || !shapes_agree(merge)) {
        return false;
    }
    json_w_key(merge->writer, key);
    return write_merged(merge);
}

static void write_action_property(const merge_t *merge) {
    json_writer_t *writer = merge->writer;
    mcpi_key(writer, "action");
    json_w_begin_object(writer);
    mcpi_key_str(writer, "type", mcpi_s("string"));
    mcpi_key(writer, "enum");
    json_w_begin_array(writer);
    for (size_t index = 0; index < merge->family->n_actions; index++) {
        json_w_string(writer, merge->family->actions[index].name);
    }
    json_w_end_array(writer);
    mcpi_key_str(writer, "description", mcpi_s(k_action_description));
    json_w_end_object(writer);
}

static bool write_properties(merge_t *merge) {
    for (size_t action = 0; action < merge->family->n_actions; action++) {
        const json_value_t *properties = json_obj_get(merge->schemas[action], mcpi_s("properties"));
        for (size_t index = 0; index < json_len(properties); index++) {
            core_str_t key = json_key_at(properties, index);
            if (!used_earlier(merge, action, key) && !write_property(merge, key)) {
                return false;
            }
        }
    }
    return true;
}

bool mcpi_family_schema(json_writer_t *writer, core_arena_t *arena, const mcp_family_t *family,
                        const json_value_t *const *schemas, size_t text_cap) {
    merge_t merge = {family, schemas, writer, arena, mcpi_frames(arena), text_cap, NULL};
    merge.uses = core_arena_alloc(arena, sizeof(*merge.uses) * family->n_actions, _Alignof(const json_value_t *));
    if (merge.frames == NULL || merge.uses == NULL) {
        return false;
    }
    json_w_begin_object(writer);
    mcpi_key_str(writer, "type", mcpi_s("object"));
    mcpi_key(writer, "properties");
    json_w_begin_object(writer);
    write_action_property(&merge);
    if (!write_properties(&merge)) {
        return false;
    }
    json_w_end_object(writer);
    mcpi_key(writer, "required");
    json_w_begin_array(writer);
    json_w_string(writer, mcpi_s("action"));
    json_w_end_array(writer);
    mcpi_key(writer, "additionalProperties");
    json_w_bool(writer, false);
    json_w_end_object(writer);
    return json_w_ok(writer);
}
