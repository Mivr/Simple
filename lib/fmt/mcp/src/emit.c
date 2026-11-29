#include "lib/fmt/mcp/src/internal.h"

static const size_t k_writer_depth_above_schema = 4;

typedef struct {
    const json_value_t *v;
    size_t next;
} dom_frame_t;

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

static bool push(dom_frame_t *stack, size_t *n, const json_value_t *v) {
    if (*n == JSON_MAX_DEPTH) {
        return false;
    }
    stack[*n].v = v;
    stack[*n].next = 0;
    *n += 1;
    return true;
}

static bool emit_dom(json_writer_t *w, dom_frame_t *stack, const json_value_t *root) {
    size_t n = 0;
    if (emit_scalar_or_open(w, root) && !push(stack, &n, root)) {
        return false;
    }
    while (n > 0) {
        dom_frame_t *top = &stack[n - 1];
        const json_value_t *child;
        if (top->next == json_len(top->v)) {
            emit_close(w, top->v);
            n -= 1;
            continue;
        }
        if (json_type(top->v) == JSON_OBJECT) {
            json_w_key(w, json_key_at(top->v, top->next));
        }
        child = json_at(top->v, top->next);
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

static bool parse_and_emit(json_writer_t *w, core_arena_t *a, core_str_t schema) {
    const json_value_t *root = NULL;
    dom_frame_t *stack;
    json_limits_t lim = json_limits_default();
    lim.max_depth = JSON_MAX_DEPTH - k_writer_depth_above_schema;
    if (json_parse(a, schema, &lim, &root, NULL) != JSON_OK || !is_object_schema(root)) {
        return false;
    }
    stack = core_arena_alloc(a, sizeof(dom_frame_t) * JSON_MAX_DEPTH, _Alignof(dom_frame_t));
    return stack != NULL && emit_dom(w, stack, root);
}

bool mcpi_emit_schema(json_writer_t *w, core_arena_t *a, core_str_t schema) {
    size_t mark = core_arena_mark(a);
    bool emitted = parse_and_emit(w, a, schema);
    return core_arena_reset_to(a, mark) && emitted;
}
