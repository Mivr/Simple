#include <string.h>

#include "lib/edge/access/tests/edgekit.h"
#include "lib/fmt/claims/claims.h"

enum { CLAIM_ROOM = 256, PATH_ROOM = 512 };

static _Alignas(16) unsigned char g_scratch[CLAIMS_SCRATCH_BYTES];
static char g_claim[CLAIM_ROOM];
static char g_path[PATH_ROOM];
static const char header_letters[3] = {'v', 'm', 'n'};
static const char *const header_lines[3] = {"MCP-Protocol-Version:", "Mcp-Method:", "Mcp-Name:"};
static const uint8_t header_bits[3] = {HTTP_HEADER_VERSION, HTTP_HEADER_METHOD, HTTP_HEADER_NAME};

static core_str_t claim_of(core_str_t token, claims_segment_t segment, const char *name) {
    size_t len = 0;
    memset(g_claim, 0, sizeof g_claim);
    if (claims_string(token, segment, core_str_from_cstr(name), g_scratch, sizeof g_scratch, g_claim, sizeof g_claim,
                      &len) != CLAIMS_OK) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){g_claim, len};
}

static bool part_is(core_str_t part, core_str_t expected) {
    return part.len == 0 || (expected.ptr != NULL && core_str_eq(part, expected));
}

static bool all_letters(core_str_t part, char letter, size_t len) {
    if (part.len != len) {
        return false;
    }
    for (size_t index = 0; index < len; index++) {
        if (part.ptr[index] != letter) {
            return false;
        }
    }
    return true;
}

static core_str_t path_of(const edgekit_form *form) {
    size_t len = 0;
    if (form->line == NULL) {
        g_path[0] = '/';
        memset(g_path + 1, 'p', form->path_bytes - 1u);
        return (core_str_t){g_path, form->path_bytes < HTTP_PATH_MAX ? form->path_bytes : HTTP_PATH_MAX};
    }
    for (const char *place = strchr(form->line, ' ') + 1; *place != ' ' && *place != '?'; place++) {
        g_path[len++] = *place;
    }
    return (core_str_t){g_path, len};
}

static uint8_t lines_present(const edgekit_form *form) {
    uint8_t present = 0;
    for (int index = 0; index < 3; index++) {
        bool written = form->headers != NULL && strstr(form->headers, header_lines[index]) != NULL;
        if (form->mcp_bytes[index] > 0 || written) {
            present = (uint8_t)(present | header_bits[index]);
        }
    }
    return present;
}

static bool head_parts_true(const edgekit_form *form, const edgekit_outcome *outcome) {
    const core_str_t values[3] = {outcome->version, outcome->method, outcome->name};
    for (int index = 0; index < 3; index++) {
        if (!all_letters(values[index], header_letters[index], form->mcp_bytes[index])) {
            return false;
        }
    }
    if (outcome->received.headers != lines_present(form)) {
        return false;
    }
    return form->chunked != 0 || all_letters(outcome->body, 'b', form->body_bytes);
}

bool edgekit_parts_true(const edgekit_case *item, const edgekit_outcome *outcome) {
    const edgekit_form *form = &edgekit_forms[item->form];
    core_str_t token = edgekit_token_text((edgekit_token)item->token);
    if (!part_is(outcome->path, path_of(form)) || !part_is(outcome->kid, claim_of(token, CLAIMS_HEADER, "kid"))) {
        return false;
    }
    if (outcome->returned != EDGE_RECEIVED) {
        return outcome->email.len == 0 && outcome->claim.len == 0;
    }
    if (!part_is(outcome->email, claim_of(token, CLAIMS_PAYLOAD, "email"))) {
        return false;
    }
    if (!part_is(outcome->claim, claim_of(token, CLAIMS_PAYLOAD, "email"))) {
        return false;
    }
    return head_parts_true(form, outcome) && (form->chunked == 0 || all_letters(outcome->body, 'b', form->body_bytes));
}

enum { WINDOW = 12 };

static bool windows_absent(core_str_t segment, const unsigned char *bytes, size_t len) {
    for (size_t start = 0; start + WINDOW <= segment.len; start++) {
        if (edgekit_contains(bytes, len, (core_str_t){segment.ptr + start, WINDOW})) {
            return false;
        }
    }
    return true;
}

bool edgekit_secret_absent(core_str_t token, const unsigned char *bytes, size_t len) {
    claims_parts_t parts;
    if (token.ptr == NULL || claims_split(token, &parts) != CLAIMS_OK) {
        return token.len < WINDOW || windows_absent(token, bytes, len);
    }
    return windows_absent(parts.payload, bytes, len) && windows_absent(parts.signature, bytes, len) &&
           windows_absent(parts.header, bytes, len);
}

bool edgekit_run_case(const edgekit_case *item, edgekit_outcome *outcome) {
    return edgekit_build_case(item) && edgekit_run(outcome) != (edge_rc)3;
}
