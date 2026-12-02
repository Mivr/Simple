#include <string.h>

#include "lib/edge/access/src/access_internal.h"

static const char token_header[] = "Cf-Access-Jwt-Assertion";
static const char origin_header[] = "Origin";
static const char version_header[] = "MCP-Protocol-Version";
static const char method_header[] = "Mcp-Method";
static const char name_header[] = "Mcp-Name";
static const char head_end[] = "\r\n\r\n";

bool edge_memory_ok(const edge_frame *frame, const edge_out *out) {
    if (frame == NULL || frame->bytes == NULL || frame->capacity == 0 || frame->len > frame->capacity) {
        return false;
    }
    return out->capacity >= EDGE_MEMORY_BYTES;
}

void edge_work_open(edge_job *job) {
    unsigned char *place = job->out->event + EDGE_TAIL_ROOM;
    size_t skew = (size_t)((uintptr_t)place % EDGE_ALIGN);
    job->work.base = skew == 0 ? place : place + (EDGE_ALIGN - skew);
    job->work.result = (edgetoken_result_t *)(void *)job->work.base;
    job->work.scratch = job->work.base + EDGE_SCRATCH_AT;
    job->work.claim = (char *)(job->work.base + EDGE_CLAIM_AT);
    job->work.used = 0;
}

void edge_work_wipe(edge_job *job) {
    if (job->work.base != NULL && job->work.used > 0) {
        memset(job->work.base, 0, job->work.used);
    }
    job->work.used = 0;
}

void edge_frame_wipe(edge_frame *frame) {
    if (frame == NULL || frame->bytes == NULL) {
        return;
    }
    memset(frame->bytes, 0, frame->len < frame->capacity ? frame->len : frame->capacity);
}

uint32_t edge_head_bytes(const unsigned char *bytes, uint32_t len) {
    size_t found = core_str_find((core_str_t){(const char *)bytes, len}, (core_str_t){head_end, sizeof head_end - 1u});
    return found == CORE_NPOS ? len : (uint32_t)found + (uint32_t)(sizeof head_end - 1u);
}

static core_str_t header_of(const httpsrv_req_t *parsed, const char *name, size_t size) {
    return httpsrv_header(parsed, (core_str_t){name, size - 1u});
}

static core_str_t method_token(const unsigned char *bytes, const httpsrv_req_t *parsed) {
    size_t before_target = (size_t)(parsed->target.ptr - (const char *)bytes);
    return (core_str_t){(const char *)bytes, before_target - 1u};
}

static void summarize(edge_job *job, const httpsrv_req_t *parsed, uint32_t consumed) {
    edge_request *request = &job->request;
    const unsigned char *bytes = job->frame->bytes;
    request->path = parsed->path;
    request->token = header_of(parsed, token_header, sizeof token_header);
    request->origin = header_of(parsed, origin_header, sizeof origin_header);
    request->version = header_of(parsed, version_header, sizeof version_header);
    request->method = header_of(parsed, method_header, sizeof method_header);
    request->name = header_of(parsed, name_header, sizeof name_header);
    request->body = parsed->body;
    request->verb = httproute_verb_of(method_token(bytes, parsed));
    request->head_bytes = edge_head_bytes(bytes, consumed);
    request->body_bytes = consumed - request->head_bytes;
}

static void refuse_frame(edge_job *job, uint16_t status, uint32_t len) {
    edge_request *request = &job->request;
    request->framing = EDGE_UNFRAMED;
    request->status = status == 0 ? EDGE_STATUS_FAILED : status;
    request->head_bytes = edge_head_bytes(job->frame->bytes, len);
    request->body_bytes = len - request->head_bytes;
}

static void settle_framed(edge_job *job, uint32_t consumed) {
    const edge_request *request = &job->request;
    size_t values = request->version.len + request->method.len + request->name.len;
    if (values > EDGE_HEADERS_MAX) {
        refuse_frame(job, EDGE_STATUS_HEAD_TOO_LARGE, consumed);
        return;
    }
    job->request.framing = EDGE_FRAMED;
}

static void settle_unframed(edge_job *job, httpsrv_rc_t outcome) {
    const edge_frame *frame = job->frame;
    if (outcome != HTTPSRV_NEED_MORE) {
        refuse_frame(job, httpsrv_status_of(outcome), frame->len);
    } else if (frame->len >= frame->capacity) {
        refuse_frame(job, EDGE_STATUS_TOO_LARGE, frame->len);
    } else if (frame->peer_done) {
        refuse_frame(job, EDGE_STATUS_BAD_REQUEST, frame->len);
    } else {
        job->request.framing = EDGE_INCOMPLETE;
    }
}

void edge_frame_request(edge_job *job) {
    httpsrv_req_t *parsed = (httpsrv_req_t *)(void *)job->work.base;
    edge_frame *frame = job->frame;
    size_t consumed = 0;
    httpsrv_rc_t outcome;
    job->work.used = sizeof *parsed;
    outcome = httpsrv_parse((char *)frame->bytes, frame->len, EDGE_BODY_MAX, parsed, &consumed);
    if (outcome != HTTPSRV_DONE || consumed > frame->len) {
        settle_unframed(job, outcome == HTTPSRV_DONE ? HTTPSRV_BAD_REQUEST : outcome);
        return;
    }
    summarize(job, parsed, (uint32_t)consumed);
    settle_framed(job, (uint32_t)consumed);
}

static edge_rc edge_settle(edge_job *job) {
    if (job->request.framing == EDGE_INCOMPLETE) {
        edge_work_wipe(job);
        return EDGE_NEED_MORE;
    }
    if (job->request.framing == EDGE_UNFRAMED) {
        job->decision.reason = HTTP_REFUSED_FRAME;
        job->decision.status = job->request.status;
        return edge_write_refused(job);
    }
    edge_decide(job);
    return job->decision.reason == 0 ? edge_write_received(job) : edge_write_refused(job);
}

edge_rc edge_access_frame(const edge_access_config *config, edge_frame *frame, uint64_t conn, edge_out *out) {
    edge_job job = {.config = config, .frame = frame, .out = out, .conn = conn};
    if (out == NULL || out->event == NULL) {
        edge_frame_wipe(frame);
        return EDGE_REFUSED;
    }
    out->len = 0;
    if (config == NULL || !edge_memory_ok(frame, out)) {
        return edge_write_failed(&job);
    }
    edge_work_open(&job);
    edge_frame_request(&job);
    return edge_settle(&job);
}
