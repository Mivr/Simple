#include "lib/fmt/mcp/src/internal.h"

static const size_t k_writer_depth_above_schema = 4;


static void emit_string(json_writer_t *w, const json_value_t *v) {
    core_str_t s = {NULL, 0};
    if (json_get_str(v, &s)) {
        json_w_string(w, s);
    }
}

static void emit_number(json_writer_t *w, const json_value_t *v) {
    core_str_t s = {NULL, 0};
    if (json_number_text(v, &s)) {
        json_w_number_text(w, s);
    }
}

static void emit_bool(json_writer_t *w, const json_value_t *v) {
    bool b = false;
    if (json_get_bool(v, &b)) {
        json_w_bool(w, b);
    }
}

static bool emit_scalar_or_open(json_writer_t *w, const json_value_t *v) {
    switch (json_type(v)) {
    case JSON_OBJECT: json_w_begin_object(w); return true;
    case JSON_ARRAY: json_w_begin_array(w); return true;
    case JSON_STRING: emit_string(w, v); return false;
    case JSON_NUMBER: emit_number(w, v); return false;
    case JSON_BOOL: emit_bool(w, v); return false;
    default: json_w_null(w); return false;
    }
}

static void emit_close(json_writer_t *w, const json_value_t *v) {
    if (json_type(v) == JSON_OBJECT) {
        json_w_end_object(w);
    } else {
        json_w_end_array(w);
    }
}

static bool push(mcpi_frame_t *stack, size_t *n, const json_value_t *v) {
    if (*n == JSON_MAX_DEPTH) {
        return false;
    }
    stack[*n].value = v;
    stack[*n].next = 0;
    *n += 1;
    return true;
}

static bool emit_dom(json_writer_t *w, mcpi_frame_t *stack, const json_value_t *root) {
    size_t n = 0;
    if (emit_scalar_or_open(w, root) && !push(stack, &n, root)) {
        return false;
    }
    while (n > 0) {
        mcpi_frame_t *top = &stack[n - 1];
        const json_value_t *child;
        if (top->next == json_len(top->value)) {
            emit_close(w, top->value);
            n -= 1;
            continue;
        }
        if (json_type(top->value) == JSON_OBJECT) {
            json_w_key(w, json_key_at(top->value, top->next));
        }
        child = json_at(top->value, top->next);
        top->next += 1;
        if (emit_scalar_or_open(w, child) && !push(stack, &n, child)) {
            return false;
        }
    }
    return json_w_ok(w);
}

static bool is_object_schema(const json_value_t *root) {
    core_str_t type = {NULL, 0};
    return json_type(root) == JSON_OBJECT && json_get_str(json_obj_get(root, mcpi_s("type")), &type) &&
           core_str_eq(type, mcpi_s("object"));
}

bool mcpi_parse_schema(core_arena_t *arena, core_str_t schema, const json_value_t **root) {
    json_limits_t limits = json_limits_default();
    limits.max_depth = JSON_MAX_DEPTH - k_writer_depth_above_schema;
    *root = NULL;
    return json_parse(arena, schema, &limits, root, NULL) == JSON_OK && is_object_schema(*root);
}

mcpi_frame_t *mcpi_frames(core_arena_t *arena) {
    return core_arena_alloc(arena, sizeof(mcpi_frame_t) * JSON_MAX_DEPTH, _Alignof(mcpi_frame_t));
}

bool mcpi_emit_value(json_writer_t *writer, mcpi_frame_t *frames, const json_value_t *value) {
    return frames != NULL && value != NULL && emit_dom(writer, frames, value);
}

bool mcpi_text_of(core_arena_t *arena, mcpi_frame_t *frames, const json_value_t *value, size_t cap,
                  core_str_t *text) {
    char *storage = core_arena_alloc(arena, cap + 1u, 1);
    core_buf_t buffer;
    json_writer_t writer;
    if (storage == NULL || !core_buf_init(&buffer, storage, cap + 1u) || !json_w_init(&writer, &buffer)) {
        return false;
    }
    if (!mcpi_emit_value(&writer, frames, value) || !json_w_done(&writer)) {
        return false;
    }
    *text = core_buf_str(&buffer);
    return true;
}

static bool parse_and_emit(json_writer_t *w, core_arena_t *a, core_str_t schema) {
    const json_value_t *root = NULL;
    if (!mcpi_parse_schema(a, schema, &root)) {
        return false;
    }
    return mcpi_emit_value(w, mcpi_frames(a), root);
}

bool mcpi_emit_schema(json_writer_t *w, core_arena_t *a, core_str_t schema) {
    size_t mark = core_arena_mark(a);
    bool emitted = parse_and_emit(w, a, schema);
    return core_arena_reset_to(a, mark) && emitted;
}
