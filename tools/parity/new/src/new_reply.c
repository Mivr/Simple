#include "lib/fmt/jdom/jdom.h"
#include "tools/parity/new/src/new_internal.h"

enum { STATUS_AT = 9, STATUS_DIGITS = 3, STATUS_OK = 200 };

static const char status_head[] = "HTTP/1.1 ";
static const char head_end[] = "\r\n\r\n";

static unsigned status_of(core_str_t response) {
    unsigned status = 0;
    if (response.ptr == NULL || response.len < STATUS_AT + STATUS_DIGITS ||
        !core_str_starts_with(response, core_str_from_cstr(status_head))) {
        return 0;
    }
    for (size_t index = STATUS_AT; index < STATUS_AT + STATUS_DIGITS; index++) {
        char digit = response.ptr[index];
        if (digit < '0' || digit > '9') {
            return 0;
        }
        status = status * 10u + (unsigned)(digit - '0');
    }
    return status;
}

static core_str_t body_of(core_str_t response) {
    size_t end = response.ptr == NULL ? CORE_NPOS : core_str_find(response, core_str_from_cstr(head_end));
    if (end == CORE_NPOS) {
        return (core_str_t){NULL, 0};
    }
    end += sizeof head_end - 1u;
    return (core_str_t){response.ptr + end, response.len - end};
}

static bool tool_text(const json_value_t *root, core_str_t *words, bool *is_error) {
    const json_value_t *result = json_obj_get(root, core_str_from_cstr("result"));
    const json_value_t *content = json_obj_get(result, core_str_from_cstr("content"));
    const json_value_t *first = json_at(content, 0);
    if (!json_get_str(json_obj_get(first, core_str_from_cstr("text")), words)) {
        return false;
    }
    *is_error = false;
    (void)json_get_bool(json_obj_get(result, core_str_from_cstr("isError")), is_error);
    return true;
}

static bool put_status(core_buf_t *text, unsigned status, core_str_t body) {
    core_buf_put_str(text, core_str_from_cstr("http "));
    core_buf_put_u64(text, status);
    if (body.len > 0) {
        core_buf_put_char(text, ' ');
        core_buf_put_str(text, body);
    }
    return true;
}

bool parity_new_reply(core_str_t response, bool tool_call, core_arena_t *arena, core_buf_t *text) {
    unsigned status = status_of(response);
    core_str_t body = body_of(response);
    const json_value_t *root = NULL;
    core_str_t words = {NULL, 0};
    bool is_error = true;
    bool parsed = status == STATUS_OK && body.len > 0 && json_parse(arena, body, NULL, &root, NULL) == JSON_OK;
    if (parsed && tool_call && tool_text(root, &words, &is_error)) {
        core_buf_put_str(text, words);
        return is_error;
    }
    if (parsed && !tool_call && json_obj_get(root, core_str_from_cstr("result")) != NULL) {
        core_buf_put_str(text, body);
        return false;
    }
    return put_status(text, status, body);
}
