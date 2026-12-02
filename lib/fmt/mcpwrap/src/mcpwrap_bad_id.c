#include "lib/fmt/mcpwrap/src/mcpwrap_internal.h"

static core_str_t text_of(const char *chars) { return core_str_from_cstr(chars); }

static void put_invalid_request(json_writer_t *writer) {
    json_w_begin_object(writer);
    json_w_key(writer, text_of("jsonrpc"));
    json_w_string(writer, text_of("2.0"));
    json_w_key(writer, text_of("id"));
    json_w_null(writer);
    json_w_key(writer, text_of("error"));
    json_w_begin_object(writer);
    json_w_key(writer, text_of("code"));
    json_w_i64(writer, MCPWRAP_INVALID_REQUEST);
    json_w_key(writer, text_of("message"));
    json_w_string(writer, text_of("Invalid Request"));
    json_w_end_object(writer);
    json_w_end_object(writer);
}

bool mcpwrap_bad_id(mcpwrap_out *out) {
    json_writer_t writer;
    if (out == NULL || out->body == NULL || core_buf_overflow(out->body)) {
        return mcpwrap_refuse(out);
    }
    core_buf_truncate(out->body, 0);
    if (!json_w_init(&writer, out->body)) {
        return mcpwrap_refuse(out);
    }
    put_invalid_request(&writer);
    if (!json_w_done(&writer)) {
        return mcpwrap_refuse(out);
    }
    out->status = (mcp_out_t){MCPWRAP_STATUS_BAD_REQUEST, true};
    return true;
}
