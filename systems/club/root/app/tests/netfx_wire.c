#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/app/tests/netfx.h"

ev_t fxn_make(uint16_t type, const void *payload, size_t n);
void fxn_reset_modules(void);
void fxn_reset_https(void);
void fxn_reset_keys(void);

enum { JUNK_TYPE = 0x0D3F };

static const char k_pull_host_key[] = "FXPULL_HOST";
static const char k_pull_token_key[] = "FXPULL_TOKEN";
static const char k_pull_default_host[] = "pull.example.com";
static const char k_push_host[] = "push.example.com";
static const char k_secret_body[] = "{\"password\":\"fake-body-secret\"}";

static void *g_sessions[2];

typedef struct {
    uint32_t builds;
    uint32_t parses;
} fxn_session_t;

static core_str_t config_value(const club_config_t *config, const char *key) {
    return config->get(config->ctx, core_str_from_cstr(key));
}

static core_str_t put_view(core_buf_t *scratch, core_str_t text) {
    size_t at = core_buf_len(scratch);
    core_buf_put_str(scratch, text);
    core_buf_put_char(scratch, '\0');
    if (core_buf_overflow(scratch)) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){core_buf_str(scratch).ptr + at, text.len};
}

static uint32_t page_of(const club_net_wanted_t *wanted) {
    uint32_t page;
    memcpy(&page, wanted->arg, sizeof page);
    return page;
}

static core_str_t page_path(core_buf_t *scratch, uint32_t page, uint32_t builds) {
    char mem[64];
    core_buf_t b;
    if (!core_buf_init(&b, mem, sizeof mem)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&b, core_str_from_cstr("/records?page="));
    core_buf_put_u64(&b, page);
    core_buf_put_str(&b, core_str_from_cstr("&build="));
    core_buf_put_u64(&b, builds);
    return put_view(scratch, core_buf_str(&b));
}

static core_str_t bearer(const club_config_t *config, core_buf_t *scratch) {
    core_str_t token = config_value(config, k_pull_token_key);
    size_t at = core_buf_len(scratch);
    if (token.ptr == NULL) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(scratch, core_str_from_cstr("Bearer "));
    core_buf_put_str(scratch, token);
    core_buf_put_char(scratch, '\0');
    return core_buf_overflow(scratch) ? (core_str_t){NULL, 0}
                                      : (core_str_t){core_buf_str(scratch).ptr + at, 7u + token.len};
}

static bool pull_build(void *session, const club_config_t *config, const club_slices_t *slices,
                       const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    fxn_session_t *s = session;
    core_str_t host = config_value(config, k_pull_host_key);
    (void)slices;
    g_sessions[0] = session;
    s->builds++;
    if (wanted->op == FXN_OP_REFUSE) {
        return false;
    }
    request->method = core_str_from_cstr(wanted->op == FXN_OP_PAGE ? "GET" : "POST");
    request->host = put_view(scratch, host.ptr != NULL ? host : core_str_from_cstr(k_pull_default_host));
    request->path = page_path(scratch, page_of(wanted), s->builds);
    request->authorization = bearer(config, scratch);
    if (wanted->op == FXN_OP_POST || wanted->op == FXN_OP_SECRET_BODY) {
        request->content_type = core_str_from_cstr("application/json");
        request->body = put_view(scratch, core_str_from_cstr(wanted->op == FXN_OP_POST ? "{\"note\":\"invented\"}"
                                                                                         : k_secret_body));
    }
    if (wanted->op == FXN_OP_EMPTY_HOST) {
        request->host = (core_str_t){"", 0};
    }
    return request->host.ptr != NULL && request->path.ptr != NULL;
}

static bool read_u32(core_str_t *rest, uint32_t *out) {
    uint64_t v = 0;
    size_t i = 0;
    for (; i < rest->len && i < 9 && rest->ptr[i] >= '0' && rest->ptr[i] <= '9'; i++) {
        v = v * 10u + (uint64_t)(rest->ptr[i] - '0');
    }
    *out = (uint32_t)v;
    rest->ptr += i;
    rest->len -= i;
    return i > 0;
}

static bool skip(core_str_t *rest, char c) {
    if (rest->len == 0 || rest->ptr[0] != c) {
        return false;
    }
    rest->ptr++;
    rest->len--;
    return true;
}

static bool more_line(core_str_t *rest, uint8_t *done_arg) {
    uint32_t page = 0;
    core_str_t word = core_str_from_cstr("more ");
    if (!core_str_starts_with(*rest, word)) {
        return false;
    }
    rest->ptr += word.len;
    rest->len -= word.len;
    if (!read_u32(rest, &page) || !skip(rest, '\n')) {
        return false;
    }
    done_arg[0] = 1;
    memcpy(done_arg + 4, &page, sizeof page);
    return true;
}

static club_net_outcome_t parse_page(core_str_t body, const club_commands_t *out, uint8_t *done_arg) {
    uint32_t lines = 0;
    while (body.len > 0) {
        uint32_t id = 0, value = 0;
        ev_t command;
        if (more_line(&body, done_arg)) {
            break;
        }
        if (!read_u32(&body, &id) || !skip(&body, ' ') || !read_u32(&body, &value) || !skip(&body, '\n')) {
            return CLUB_NET_BAD_ANSWER;
        }
        command = fxn_put(id, value);
        (void)out->command(out->ctx, &command);
        lines++;
    }
    memcpy(done_arg + 8, &lines, sizeof lines);
    return body.len == 0 ? CLUB_NET_OK : CLUB_NET_BAD_ANSWER;
}

typedef struct {
    uint16_t made_as;
    uint16_t sent_as;
    fxn_record_t record;
    bool null;
} junk_t;

static const junk_t k_junk[] = {
    {FXN_PUT, JUNK_TYPE, {1, 5}, false},
    {FXN_PUT, CLUB_TICK, {1, 5}, false},
    {FXN_STORED, FXN_STORED, {1, 5}, false},
    {FXN_PUT, FXN_PUT, {0, 0}, true},
    {FXN_PUT, FXN_PUT, {FXN_RECORDS_CAP + 7u, 1}, false},
    {FXN_PUT, FXN_PUT, {3, 33}, false},
};

static uint32_t issue_junk(const club_commands_t *out) {
    uint32_t ran = 0;
    for (size_t i = 0; i < sizeof k_junk / sizeof k_junk[0]; i++) {
        ev_t e = fxn_make(k_junk[i].made_as, &k_junk[i].record, sizeof k_junk[i].record);
        e.h.type = k_junk[i].sent_as;
        ran += out->command(out->ctx, k_junk[i].null ? NULL : &e) ? 1u : 0u;
    }
    return ran;
}

static club_net_outcome_t outcome_of_status(uint16_t status) {
    if (status == 401) {
        return CLUB_NET_UNAUTHORIZED;
    }
    return status == 429 ? CLUB_NET_LIMITED : CLUB_NET_REFUSED;
}

static club_net_outcome_t pull_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status,
                                     core_str_t body, core_arena_t *arena, const club_commands_t *out,
                                     uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    fxn_session_t *s = session;
    unsigned char *scratch = core_arena_alloc(arena, 64, 8);
    s->parses++;
    if (scratch == NULL) {
        return CLUB_NET_BAD_ANSWER;
    }
    memset(scratch, 0x5A, 64);
    if (http_status != 200) {
        return outcome_of_status(http_status);
    }
    if (wanted->op == FXN_OP_JUNK) {
        uint32_t ran = issue_junk(out);
        memcpy(done_arg + 8, &ran, sizeof ran);
        return CLUB_NET_OK;
    }
    return parse_page(body, out, done_arg);
}

static bool status_of(const void *sync_slice, club_sync_status_t *out) {
    (void)sync_slice;
    memset(out, 0, sizeof *out);
    return true;
}

static bool push_build(void *session, const club_config_t *config, const club_slices_t *slices,
                       const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    (void)config;
    (void)slices;
    (void)wanted;
    g_sessions[1] = session;
    request->method = core_str_from_cstr("GET");
    request->host = put_view(scratch, core_str_from_cstr(k_push_host));
    request->path = core_str_from_cstr("/push");
    return request->host.ptr != NULL;
}

static club_net_outcome_t push_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status,
                                     core_str_t body, core_arena_t *arena, const club_commands_t *out,
                                     uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    (void)session;
    (void)wanted;
    (void)body;
    (void)arena;
    (void)out;
    done_arg[0] = 0;
    return http_status == 200 ? CLUB_NET_OK : CLUB_NET_REFUSED;
}

club_adapter_t fxn_pull_adapter;
club_adapter_t fxn_push_adapter;

void *fxn_session_seen(size_t adapter_index) {
    return adapter_index < 2 ? g_sessions[adapter_index] : NULL;
}

void fxn_reset(void) {
    fxn_reset_modules();
    fxn_reset_https();
    fxn_reset_keys();
    g_sessions[0] = NULL;
    g_sessions[1] = NULL;
    fxn_pull_adapter = (club_adapter_t){"pull", FXN_PULL_ID, FXN_SLICE_PROBE, FXN_PULL_SESSION_BYTES,
                                        pull_build, pull_parse, status_of};
    fxn_push_adapter = (club_adapter_t){"push", FXN_PUSH_ID, FXN_SLICE_PROBE, FXN_PUSH_SESSION_BYTES,
                                        push_build, push_parse, status_of};
}
