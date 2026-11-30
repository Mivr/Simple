#include "lib/fmt/mcp/src/internal.h"

enum { LINE_FRAME_BYTES = 40, ARGUMENT_FRAME_BYTES = 13 };

static const char k_how_to_call[] = "Give action and that action's arguments; others are refused. Answers may name an "
                                    "action by its old tool name, shown in parentheses.";
static const char k_required_mark[] = " (required)";

static const json_value_t *properties_of(const json_value_t *schema) {
    return json_obj_get(schema, mcpi_s("properties"));
}

static bool is_required(const json_value_t *schema, core_str_t key) {
    const json_value_t *required = json_obj_get(schema, mcpi_s("required"));
    for (size_t index = 0; index < json_len(required); index++) {
        core_str_t name = {NULL, 0};
        if (json_get_str(json_at(required, index), &name) && core_str_eq(name, key)) {
            return true;
        }
    }
    return false;
}

static size_t line_bound(const mcp_action_t *action, const json_value_t *schema) {
    const json_value_t *properties = properties_of(schema);
    size_t bound = action->name.len + action->tool.len + action->summary.len + LINE_FRAME_BYTES;
    for (size_t index = 0; index < json_len(properties); index++) {
        bound += json_key_at(properties, index).len + ARGUMENT_FRAME_BYTES;
    }
    return bound;
}

static void put_arguments(core_buf_t *text, const json_value_t *schema) {
    const json_value_t *properties = properties_of(schema);
    if (json_len(properties) == 0) {
        core_buf_put_str(text, mcpi_s(" No arguments."));
        return;
    }
    core_buf_put_str(text, mcpi_s(" Arguments: "));
    for (size_t index = 0; index < json_len(properties); index++) {
        core_str_t key = json_key_at(properties, index);
        if (index > 0) {
            core_buf_put_str(text, mcpi_s(", "));
        }
        core_buf_put_str(text, key);
        if (is_required(schema, key)) {
            core_buf_put_str(text, mcpi_s(k_required_mark));
        }
    }
    core_buf_put_char(text, '.');
}

static void put_line(core_buf_t *text, const mcp_action_t *action, const json_value_t *schema) {
    core_buf_put_str(text, mcpi_s("\n- "));
    core_buf_put_str(text, action->name);
    core_buf_put_str(text, mcpi_s(" ("));
    core_buf_put_str(text, action->tool);
    core_buf_put_str(text, mcpi_s("): "));
    core_buf_put_str(text, action->summary);
    put_arguments(text, schema);
}

bool mcpi_family_description(core_arena_t *arena, const mcp_family_t *family, const json_value_t *const *schemas,
                             core_str_t *text) {
    size_t cap = family->summary.len + sizeof k_how_to_call;
    char *storage;
    core_buf_t buffer;
    for (size_t index = 0; index < family->n_actions; index++) {
        cap += line_bound(&family->actions[index], schemas[index]);
    }
    storage = core_arena_alloc(arena, cap + 1u, 1);
    if (storage == NULL || !core_buf_init(&buffer, storage, cap + 1u)) {
        return false;
    }
    core_buf_put_str(&buffer, family->summary);
    core_buf_put_char(&buffer, '\n');
    core_buf_put_str(&buffer, mcpi_s(k_how_to_call));
    for (size_t index = 0; index < family->n_actions; index++) {
        put_line(&buffer, &family->actions[index], schemas[index]);
    }
    *text = core_buf_str(&buffer);
    return !core_buf_overflow(&buffer);
}
