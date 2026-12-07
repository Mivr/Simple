#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_production.h"

static const char USER_AGENT[] = "simple-club/0.2";

static int64_t shim_connect(void *context, int descriptor, const pnet_addr_t *addr, uint16_t port) {
    root_httpsx *transport = context;
    transport->connect_began = true;
    return transport->net->connect(context, descriptor, addr, port);
}

static https_outcome outcome_of(httpsx_rc_t result) {
    switch (result) {
    case HTTPSX_OK: return HTTPS_ANSWERED;
    case HTTPSX_E_UNREACHABLE: return HTTPS_UNREACHABLE;
    case HTTPSX_E_TLS: return HTTPS_TLS;
    case HTTPSX_E_TIMEOUT: return HTTPS_TIMEOUT;
    case HTTPSX_E_TOO_LARGE: return HTTPS_TOO_LARGE;
    case HTTPSX_E_BAD_ANSWER: return HTTPS_BAD_ANSWER;
    case HTTPSX_E_REQUEST: return HTTPS_BAD_ANSWER;
    }
    return HTTPS_BAD_ANSWER;
}

static https_outcome exchange(void *context, const root_asked *asked) {
    root_httpsx *transport = context;
    const https_exchange *call = asked->exchange;
    https_reply *reply = asked->reply;
    const https_wire *wire = call->wire;
    httpsx_request_t request = {wire->method, wire->host, wire->path, wire->content_type, wire->authorization, wire->body};
    httpsx_response_t response = {0, 0, 0};
    httpsx_rc_t result;
    transport->connect_began = false;
    result = httpsx_exchange(&transport->client, &request, call->deadline_ms, (char *)call->answer, call->capacity,
                             &response);
    memset(reply, 0, sizeof *reply);
    reply->exchanged = transport->connect_began ? 1u : 0u;
    reply->status = response.status;
    reply->retry_after_s = response.retry_after_s;
    reply->body_len = response.body_len;
    return outcome_of(result);
}

static void configure(root_httpsx *transport, httpsx_config_t *config) {
    memset(config, 0, sizeof *config);
    config->net = &transport->shim;
    config->net_ctx = transport;
    config->user_agent = (core_str_t){USER_AGENT, sizeof USER_AGENT - 1u};
    config->heap = transport->heap;
    config->heap_size = sizeof transport->heap;
    config->out = transport->outgoing;
    config->out_cap = sizeof transport->outgoing;
    config->in = transport->incoming;
    config->in_cap = sizeof transport->incoming;
}

bool root_httpsx_init(root_httpsx *transport, const pnet_sys_t *net, ports_clock_t clock, ports_wall_t wall) {
    httpsx_config_t config;
    if (transport == NULL || net == NULL) return false;
    transport->net = net;
    transport->shim = *net;
    transport->shim.connect = shim_connect;
    transport->connect_began = false;
    configure(transport, &config);
    config.clock = clock;
    config.wall = wall;
    return httpsx_init(&transport->client, &config);
}

root_exchanger root_httpsx_transport(root_httpsx *transport) {
    return (root_exchanger){.context = transport, .exchange = exchange};
}
