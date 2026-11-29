#include "systems/club/root/route/route.h"

static const char k_mcp_path[] = "/mcp";
static const char k_allow[] = "Allow";
static const char k_post[] = "POST";
static const char k_content_type[] = "Content-Type";
static const char k_json[] = "application/json";
static const char k_origin[] = "Origin";
static const char k_protocol_version[] = "MCP-Protocol-Version";
static const char k_mcp_method[] = "Mcp-Method";
static const char k_mcp_name[] = "Mcp-Name";

static core_str_t view(const char *text, size_t size_with_nul) {
    return (core_str_t){text, size_with_nul - 1u};
}

static route_reply_t with_header(uint16_t status, core_str_t name, core_str_t value, core_str_t body) {
    route_reply_t r = route_bare(status);
    r.hdr[0] = (httpsrv_hdr_t){name, value};
    r.n_hdr = 1;
    r.body = body;
    return r;
}

route_reply_t route_bare(uint16_t status) {
    route_reply_t r;
    r.status = status;
    r.hdr[0] = (httpsrv_hdr_t){{NULL, 0}, {NULL, 0}};
    r.n_hdr = 0;
    r.body = (core_str_t){NULL, 0};
    return r;
}

route_reply_t route_parse_error(httpsrv_rc_t rc) {
    uint16_t status = httpsrv_status_of(rc);
    return route_bare(status == 0 ? 500 : status);
}

static bool origin_allowed(const httpsrv_req_t *req, const route_origins_t *origins) {
    core_str_t origin = httpsrv_header(req, view(k_origin, sizeof k_origin));
    if (origin.ptr == NULL) {
        return true;
    }
    for (size_t i = 0; i < origins->n_allowed; i++) {
        if (core_str_eq(origin, origins->allowed[i])) {
            return true;
        }
    }
    return false;
}

static mcp_in_t mcp_input_of(const httpsrv_req_t *req) {
    mcp_in_t in;
    in.protocol_version = httpsrv_header(req, view(k_protocol_version, sizeof k_protocol_version));
    in.method = httpsrv_header(req, view(k_mcp_method, sizeof k_mcp_method));
    in.name = httpsrv_header(req, view(k_mcp_name, sizeof k_mcp_name));
    in.body = req->body;
    return in;
}

static route_reply_t call_mcp(const httpsrv_req_t *req, const mcp_server_t *srv, const route_work_t *work) {
    core_buf_t text, body;
    mcp_in_t in = mcp_input_of(req);
    mcp_out_t out;
    if (!core_buf_init(&text, work->text, work->text_cap) || !core_buf_init(&body, work->body, work->body_cap)) {
        return route_bare(500);
    }
    if (!mcp_handle(srv, &in, work->scratch, &text, &body, &out)) {
        return route_bare(500);
    }
    if (!out.has_body) {
        return route_bare(out.status);
    }
    return with_header(out.status, view(k_content_type, sizeof k_content_type), view(k_json, sizeof k_json),
                       core_buf_str(&body));
}

route_reply_t route_request(const httpsrv_req_t *req, const route_origins_t *origins, const mcp_server_t *srv,
                            const route_work_t *work) {
    if (req == NULL || origins == NULL || srv == NULL || work == NULL ||
        (origins->allowed == NULL && origins->n_allowed > 0)) {
        return route_bare(500);
    }
    if (!origin_allowed(req, origins)) {
        return route_bare(403);
    }
    if (!core_str_eq(req->path, view(k_mcp_path, sizeof k_mcp_path))) {
        return route_bare(404);
    }
    if (req->method != HTTPSRV_POST) {
        return with_header(405, view(k_allow, sizeof k_allow), view(k_post, sizeof k_post), (core_str_t){NULL, 0});
    }
    return call_mcp(req, srv, work);
}

bool route_write(const route_reply_t *reply, core_buf_t *out) {
    if (reply == NULL || out == NULL || reply->n_hdr > ROUTE_MAX_HEADERS) {
        return false;
    }
    return httpsrv_write_response(out, reply->status, reply->hdr, reply->n_hdr, reply->body, false);
}
