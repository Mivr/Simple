#include "lib/fmt/mcpwrap/src/mcpwrap_internal.h"

enum { LEGACY_VERSIONS = 3 };

static const core_str_t legacy_versions[LEGACY_VERSIONS] = {
    {"2025-11-25", 10},
    {"2025-06-18", 10},
    {"2025-03-26", 10},
};

static core_str_t text_of(const char *chars) { return core_str_from_cstr(chars); }

static bool text_readable(core_str_t text) { return text.ptr != NULL || text.len == 0; }

static bool modern(core_str_t version) {
    if (version.ptr == NULL) {
        return false;
    }
    for (size_t index = 0; index < LEGACY_VERSIONS; index++) {
        if (core_str_eq(version, legacy_versions[index])) {
            return false;
        }
    }
    return true;
}

static bool out_usable(const mcpwrap_out *out) {
    if (out == NULL || out->arena == NULL) {
        return false;
    }
    return mcpwrap_buffer_fresh(out->text) && mcpwrap_buffer_fresh(out->body) && mcpwrap_buffer_fresh(out->args);
}

static bool reply_usable(const mcpwrap_server *server, const mcpwrap_reply *reply) {
    if (!text_readable(reply->id_text) || !text_readable(reply->text) || reply->family >= server->server.n_families) {
        return false;
    }
    return reply->action < server->server.families[reply->family].n_actions;
}

static bool answer_usable(const mcpwrap_server *server, const mcpwrap_reply *reply, const mcpwrap_out *out) {
    if (server == NULL || reply == NULL || !out_usable(out) || !mcpwrap_view_sound(server)) {
        return false;
    }
    return reply_usable(server, reply);
}

static void put_key_text(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, text_of(key));
    json_w_string(writer, value);
}

static void put_id(json_writer_t *writer, const json_value_t *identity) {
    core_str_t text = {NULL, 0};
    json_w_key(writer, text_of("id"));
    if (json_get_str(identity, &text)) {
        json_w_string(writer, text);
    } else if (json_number_text(identity, &text)) {
        json_w_number_text(writer, text);
    } else {
        json_w_null(writer);
    }
}

static void put_meta(json_writer_t *writer, core_str_t version) {
    json_w_key(writer, text_of("_meta"));
    json_w_begin_object(writer);
    put_key_text(writer, "io.modelcontextprotocol/protocolVersion", version);
    json_w_key(writer, text_of("io.modelcontextprotocol/clientCapabilities"));
    json_w_begin_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static void put_params(json_writer_t *writer, const mcp_family_t *family, uint16_t action, core_str_t version) {
    json_w_key(writer, text_of("params"));
    json_w_begin_object(writer);
    put_key_text(writer, "name", family->name);
    json_w_key(writer, text_of("arguments"));
    json_w_begin_object(writer);
    put_key_text(writer, "action", family->actions[action].name);
    json_w_end_object(writer);
    if (modern(version)) {
        put_meta(writer, version);
    }
    json_w_end_object(writer);
}

static bool request_built(const mcpwrap_server *server, const mcpwrap_reply *reply, const mcpwrap_out *out) {
    const json_value_t *identity = NULL;
    json_writer_t writer;
    json_type_t kind = JSON_NONE;
    if (json_parse(out->arena, reply->id_text, NULL, &identity, NULL) != JSON_OK || !json_w_init(&writer, out->args)) {
        return false;
    }
    kind = json_type(identity);
    if (kind != JSON_STRING && kind != JSON_NUMBER) {
        return false;
    }
    json_w_begin_object(&writer);
    put_key_text(&writer, "jsonrpc", text_of("2.0"));
    put_id(&writer, identity);
    put_key_text(&writer, "method", text_of("tools/call"));
    put_params(&writer, &server->server.families[reply->family], reply->action, reply->headers.protocol_version);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static bool answer_run(mcpwrap_server *server, const mcpwrap_reply *reply, mcpwrap_out *out) {
    mcp_in_t request = {reply->headers.protocol_version, reply->headers.method, reply->headers.name,
                        core_buf_str(out->args)};
    bool handled = false;
    mcpwrap_start(server, MCPWRAP_PHASE_ANSWER, out);
    server->work.is_error = reply->is_error != 0;
    server->work.failed = reply->failed != 0;
    server->work.text = reply->text;
    handled = mcp_handle(&server->server, &request, out->arena, out->text, out->body, &out->status);
    server->work.phase = MCPWRAP_PHASE_IDLE;
    return handled && server->work.captured != 0;
}

bool mcpwrap_answer(mcpwrap_server *server, const mcpwrap_reply *reply, mcpwrap_out *out) {
    size_t mark = 0;
    bool built = false;
    if (!answer_usable(server, reply, out)) {
        return mcpwrap_refuse(out);
    }
    mark = core_arena_mark(out->arena);
    built = request_built(server, reply, out);
    if (!core_arena_reset_to(out->arena, mark) || !built || !answer_run(server, reply, out)) {
        return mcpwrap_refuse(out);
    }
    return true;
}
