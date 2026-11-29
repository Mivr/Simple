#include <string.h>

#include "systems/club/d1/d1wire/src/d1wire_internal.h"

static const char method[] = "POST";
static const char host[] = "api.cloudflare.com";
static const char content_type[] = "application/json";
static const char bearer[] = "Bearer ";

static core_str_t literal(const char *text) { return core_str_from_cstr(text); }

static core_str_t written_since(const core_buf_t *scratch, size_t from) {
    return (core_str_t){scratch->data + from, scratch->len - from};
}

static bool request_write(const d1_config_t *config, const club_slices_t *slices, const club_net_wanted_t *wanted,
                          core_buf_t *scratch, club_request_t *request) {
    size_t path_at = scratch->len, auth_at, auth_end, body_at;
    core_buf_put_str(scratch, literal("/client/v4/accounts/"));
    core_buf_put_str(scratch, config->account);
    core_buf_put_str(scratch, literal("/d1/database/"));
    core_buf_put_str(scratch, config->database);
    core_buf_put_str(scratch, literal("/query"));
    auth_at = scratch->len;
    core_buf_put_str(scratch, literal(bearer));
    core_buf_put_str(scratch, config->token);
    auth_end = scratch->len;
    if (core_buf_overflow(scratch) || !d1_body_write(config, slices, wanted, scratch, &body_at)) return false;
    if (core_buf_overflow(scratch)) return false;
    request->method = literal(method);
    request->host = literal(host);
    request->path = (core_str_t){scratch->data + path_at, auth_at - path_at};
    request->content_type = literal(content_type);
    request->authorization = (core_str_t){scratch->data + auth_at, auth_end - auth_at};
    request->body = written_since(scratch, body_at);
    return true;
}

static bool build_args_ok(const void *session, const club_config_t *config, const club_slices_t *slices,
                          const club_net_wanted_t *wanted, const core_buf_t *scratch, const club_request_t *request) {
    if (session == NULL || config == NULL || slices == NULL || wanted == NULL || scratch == NULL) return false;
    if (request == NULL || config->get == NULL || scratch->data == NULL || scratch->overflow) return false;
    return d1_wanted_ok(wanted);
}

bool d1wire_build(void *session, const club_config_t *config, const club_slices_t *slices,
                  const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    d1_config_t read;
    size_t start;
    if (!build_args_ok(session, config, slices, wanted, scratch, request) || !d1_config_read(config, &read)) {
        return false;
    }
    start = scratch->len;
    if (!request_write(&read, slices, wanted, scratch, request)) {
        core_buf_truncate(scratch, start);
        scratch->overflow = false;
        return false;
    }
    d1_session_load(session, &read);
    return true;
}
