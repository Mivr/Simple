#include "tools/parity/sweep/src/sweep_internal.h"

static char prefix_room[128];

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

const json_value_t *sweep_tool_at(const sweep_list_t *list, size_t position) {
    return json_at(list->tools, position);
}

const json_value_t *sweep_properties_of(const json_value_t *tool) {
    return json_obj_get(json_obj_get(tool, key("inputSchema")), key("properties"));
}

const json_value_t *sweep_actions_of(const json_value_t *tool) {
    return json_obj_get(json_obj_get(sweep_properties_of(tool), key("action")), key("enum"));
}

static bool locate(const sweep_list_t *list, size_t index, const json_value_t **tool, size_t *action) {
    size_t position;
    for (position = 0; position < list->tool_count; position++) {
        const json_value_t *current = sweep_tool_at(list, position);
        size_t count = json_len(sweep_actions_of(current));
        if (index < count) {
            *tool = current;
            *action = index;
            return true;
        }
        index -= count;
    }
    return false;
}

size_t sweep_action_count(const sweep_list_t *list) {
    size_t total = 0;
    size_t position;
    if (list == NULL) {
        return 0;
    }
    for (position = 0; position < list->tool_count; position++) {
        total += json_len(sweep_actions_of(sweep_tool_at(list, position)));
    }
    return total;
}

static bool action_prefix(core_buf_t *prefix, core_str_t action) {
    if (!core_buf_init(prefix, prefix_room, sizeof prefix_room)) {
        return false;
    }
    core_buf_put_str(prefix, key("- "));
    core_buf_put_str(prefix, action);
    core_buf_put_str(prefix, key(" ("));
    return !core_buf_overflow(prefix);
}

static bool action_line(core_str_t description, core_str_t action, core_str_t *line) {
    core_buf_t prefix;
    core_str_t rest = description;
    core_str_t tail;
    bool more = action_prefix(&prefix, action);
    while (more) {
        more = core_str_split_once(rest, key("\n"), line, &tail);
        if (core_str_starts_with(*line, core_buf_str(&prefix))) {
            return true;
        }
        rest = tail;
    }
    return false;
}

static bool add_argument(sweep_job *job, core_str_t entry, const json_value_t *properties) {
    core_str_t name = entry;
    bool required = core_str_split_once(entry, key(" (required)"), &name, NULL);
    const json_value_t *schema = json_obj_get(properties, name);
    if (schema == NULL || job->arg_count == SWEEP_ARGS_MAX) {
        return false;
    }
    job->args[job->arg_count] = (sweep_arg){name, schema, required};
    job->arg_count++;
    return true;
}

static bool parse_entries(sweep_job *job, core_str_t entries, const json_value_t *properties) {
    core_str_t head;
    core_str_t tail;
    while (core_str_split_once(entries, key(", "), &head, &tail)) {
        if (!add_argument(job, head, properties)) {
            return false;
        }
        entries = tail;
    }
    return add_argument(job, entries, properties);
}

static bool parse_arguments(sweep_job *job, core_str_t line, const json_value_t *properties) {
    core_str_t head;
    core_str_t entries;
    if (!core_str_split_once(line, key("Arguments: "), &head, &entries)) {
        return core_str_find(line, key("No arguments.")) != CORE_NPOS;
    }
    if (entries.len == 0 || entries.ptr[entries.len - 1u] != '.') {
        return false;
    }
    entries.len--;
    return parse_entries(job, entries, properties);
}

static sweep_rc read_names(sweep_job *job, const json_value_t *tool, size_t action) {
    core_str_t description;
    core_str_t line;
    const json_value_t *properties = sweep_properties_of(tool);
    bool named = json_get_str(json_obj_get(tool, key("name")), &job->family) &&
                 json_get_str(json_at(sweep_actions_of(tool), action), &job->action);
    if (!named || json_type(properties) != JSON_OBJECT) {
        return SWEEP_E_LIST;
    }
    if (!json_get_str(json_obj_get(tool, key("description")), &description) || !action_line(description, job->action, &line)) {
        return SWEEP_E_LIST;
    }
    return parse_arguments(job, line, properties) ? SWEEP_OK : SWEEP_E_LIST;
}

sweep_rc sweep_job_open(sweep_job *job, const sweep_list_t *list, size_t index, core_buf_t *out) {
    const json_value_t *tool = NULL;
    size_t action = 0;
    if (job == NULL || list == NULL) {
        return SWEEP_E_ARG;
    }
    if (!locate(list, index, &tool, &action)) {
        return SWEEP_E_INDEX;
    }
    job->out = out;
    job->arg_count = 0;
    if (!core_buf_init(&job->scratch, job->scratch_room, sizeof job->scratch_room)) {
        return SWEEP_E_ARG;
    }
    return read_names(job, tool, action);
}

static bool every_action_reads(const sweep_list_t *list) {
    size_t index;
    size_t total = sweep_action_count(list);
    for (index = 0; index < total; index++) {
        if (sweep_job_open(sweep_job_shared(), list, index, NULL) != SWEEP_OK) {
            return false;
        }
    }
    return true;
}

sweep_rc sweep_load(sweep_list_t *list, core_arena_t *arena, core_str_t tools_list) {
    const json_value_t *root = NULL;
    const json_value_t *tools;
    if (list == NULL || arena == NULL || (tools_list.ptr == NULL && tools_list.len > 0)) {
        return SWEEP_E_ARG;
    }
    list->tools = NULL;
    list->tool_count = 0;
    if (json_parse(arena, tools_list, NULL, &root, NULL) != JSON_OK) {
        return SWEEP_E_LIST;
    }
    tools = json_obj_get(json_obj_get(root, key("result")), key("tools"));
    if (json_type(tools) != JSON_ARRAY) {
        return SWEEP_E_LIST;
    }
    list->tools = tools;
    list->tool_count = json_len(tools);
    return every_action_reads(list) ? SWEEP_OK : SWEEP_E_LIST;
}

sweep_rc sweep_case_name(const sweep_list_t *list, size_t index, core_buf_t *name) {
    sweep_job *job = sweep_job_shared();
    sweep_rc result = sweep_job_open(job, list, index, NULL);
    if (result != SWEEP_OK || name == NULL) {
        return result == SWEEP_OK ? SWEEP_E_ARG : result;
    }
    core_buf_put_str(name, job->family);
    core_buf_put_char(name, '.');
    core_buf_put_str(name, job->action);
    return core_buf_overflow(name) ? SWEEP_E_FULL : SWEEP_OK;
}

const char *sweep_rc_text(sweep_rc result) {
    static const char *const texts[] = {"ok", "a bad argument", "the tool list cannot be read", "no such action", "the case does not fit"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
