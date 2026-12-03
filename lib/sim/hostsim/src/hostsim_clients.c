#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/src/hostsim_internal.h"

static hostsim_client *open_client(hostsim *sim, uint64_t at_ms) {
    hostsim_client *client;
    if (sim == NULL || sim->client_count >= HOSTSIM_CLIENTS) return NULL;
    client = &sim->clients[sim->client_count++];
    memset(client, 0, offsetof(hostsim_client, request));
    client->arrive_ms = at_ms;
    client->end_ms = UINT64_MAX;
    client->reset_ms = UINT64_MAX;
    return client;
}

static hostsim_client *client_at(hostsim *sim, uint32_t client) {
    if (sim == NULL || client == 0 || client > sim->client_count) return NULL;
    return &sim->clients[client - 1u];
}

static bool add_chunk(hostsim_client *client, uint64_t at_ms, core_str_t bytes) {
    if (client->chunk_count >= HOSTSIM_CHUNKS || bytes.len > HOSTSIM_REQUEST_BYTES - client->request_len) return false;
    if (bytes.len > 0) memcpy(client->request + client->request_len, bytes.ptr, bytes.len);
    client->request_len += (uint32_t)bytes.len;
    client->chunks[client->chunk_count++] = (hostsim_chunk){.at_ms = at_ms, .end = client->request_len};
    return true;
}

uint32_t hostsim_client_at(hostsim *sim, uint64_t at_ms, const void *bytes, uint32_t len) {
    hostsim_client *client;
    if (len > HOSTSIM_REQUEST_BYTES || (bytes == NULL && len > 0)) return 0;
    client = open_client(sim, at_ms);
    if (client == NULL) return 0;
    (void)add_chunk(client, at_ms, (core_str_t){bytes, len});
    return sim->client_count;
}

bool hostsim_client_more(hostsim *sim, uint32_t client, uint64_t at_ms, core_str_t bytes) {
    hostsim_client *found = client_at(sim, client);
    if (found == NULL || (bytes.ptr == NULL && bytes.len > 0)) return false;
    return add_chunk(found, at_ms, bytes);
}

bool hostsim_client_end(hostsim *sim, uint32_t client, uint64_t at_ms) {
    hostsim_client *found = client_at(sim, client);
    if (found == NULL) return false;
    found->end_ms = at_ms;
    return true;
}

bool hostsim_client_reset(hostsim *sim, uint32_t client, uint64_t at_ms) {
    hostsim_client *found = client_at(sim, client);
    if (found == NULL) return false;
    found->reset_ms = at_ms;
    return true;
}

static void put_line(core_buf_t *text, const char *name, core_str_t value) {
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, value);
    core_buf_put_str(text, core_str_from_cstr("\r\n"));
}

static void put_request(core_buf_t *text, const hostsim_request *request) {
    core_str_t path = request->path.len > 0 ? request->path : core_str_from_cstr("/mcp");
    core_buf_put_str(text, core_str_from_cstr("POST "));
    core_buf_put_str(text, path);
    core_buf_put_str(text, core_str_from_cstr(" HTTP/1.1\r\nHost: 127.0.0.1\r\n"));
    core_buf_put_str(text, core_str_from_cstr("Content-Type: application/json\r\n"));
    core_buf_put_str(text, core_str_from_cstr("Accept: application/json, text/event-stream\r\n"));
    if (request->token.len > 0) put_line(text, "Cf-Access-Jwt-Assertion: ", request->token);
    core_buf_put_str(text, request->headers);
    core_buf_put_str(text, core_str_from_cstr("Content-Length: "));
    core_buf_put_u64(text, request->body.len);
    core_buf_put_str(text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(text, request->body);
}

uint32_t hostsim_post(hostsim *sim, uint64_t at_ms, const hostsim_request *request) {
    hostsim_client *client;
    core_buf_t text;
    if (request == NULL) return 0;
    client = open_client(sim, at_ms);
    if (client == NULL) return 0;
    if (!core_buf_init(&text, (char *)client->request, HOSTSIM_REQUEST_BYTES)) return 0;
    put_request(&text, request);
    if (core_buf_overflow(&text)) {
        sim->client_count--;
        return 0;
    }
    client->request_len = (uint32_t)core_buf_len(&text);
    client->chunks[client->chunk_count++] = (hostsim_chunk){.at_ms = at_ms, .end = client->request_len};
    return sim->client_count;
}

const hostsim_client *hostsim_client_of(const hostsim *sim, uint32_t client) {
    if (sim == NULL || client == 0 || client > sim->client_count) return NULL;
    return &sim->clients[client - 1u];
}

core_str_t hostsim_answer_of(const hostsim *sim, uint32_t client) {
    const hostsim_client *found = hostsim_client_of(sim, client);
    if (found == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)found->answer, found->answer_len};
}

core_str_t hostsim_body_of(const hostsim *sim, uint32_t client) {
    core_str_t answer = hostsim_answer_of(sim, client);
    core_str_t head;
    core_str_t body;
    if (!core_str_split_once(answer, core_str_from_cstr("\r\n\r\n"), &head, &body)) return (core_str_t){NULL, 0};
    return body;
}

bool hostsim_settled(const hostsim *sim, uint32_t client) {
    const hostsim_client *found = hostsim_client_of(sim, client);
    return found != NULL && (found->closed || found->refused);
}
