#include <string.h>

#include "lib/edge/access/tests/edgekit.h"
#include "lib/fmt/keyset/keyset.h"

const char edgekit_reader_email[] = "invoice-reader@service.invalid";
const char edgekit_origin[] = "https://app.club-team.example.net";

static const char other_issuer[] = "https://other-team.example.net";
static const char other_host[] = "other-team.example.net";
static const char other_audience[] = "0f1e2d3c4b5a69788796a5b4c3d2e1ff";
static const char mcp_path[] = "/mcp";

static signin_store g_keys;
static endpoints_rows g_rows;
static edge_access_config g_config;
static edge_frame g_frame;
static edge_out g_out;
static unsigned char g_read[EDGEKIT_READ_BYTES];
static unsigned char g_event[EDGEKIT_EVENT_BYTES];
static _Alignas(16) unsigned char g_parse[KEYSET_SCRATCH_BYTES];

static const signin_store *keys_reader(void *context) {
    return context;
}

static const endpoints_rows *rows_reader(void *context) {
    return context;
}

static core_str_t text(const char *value) {
    return core_str_from_cstr(value);
}

static bool fill_keys(signin_store *keys, const char *host) {
    keyset_doc_stats_t stats;
    keyset_scratch_t scratch = {g_parse, sizeof g_parse};
    memset(keys, 0, sizeof *keys);
    if (keyset_parse_doc(text(edgekit_doc_reserved), scratch, &keys->store, &stats) != KEYSET_OK) {
        return false;
    }
    keys->issuer_bytes = (uint16_t)strlen(host);
    memcpy(keys->issuer, host, keys->issuer_bytes);
    keys->store.fetched_utc = EDGEKIT_FETCHED;
    keys->age_known = 1;
    keys->age_s = EDGEKIT_NOW - EDGEKIT_FETCHED;
    return true;
}

static void fill_rows(void) {
    memset(&g_rows, 0, sizeof g_rows);
    g_rows.endpoint_count = 1;
    memcpy(g_rows.endpoints[0].path, mcp_path, sizeof mcp_path - 1u);
    g_rows.endpoints[0].path_bytes = (uint8_t)(sizeof mcp_path - 1u);
    g_rows.endpoints[0].verbs = 1u;
    g_rows.endpoints[0].serve = ENDPOINTS_SERVE_MCP;
    g_rows.endpoints[0].accepted = 1u;
}

static void fill_config(uint8_t mode) {
    memset(&g_config, 0, sizeof g_config);
    g_config.keys = keys_reader;
    g_config.keys_context = &g_keys;
    g_config.endpoints = rows_reader;
    g_config.endpoints_context = &g_rows;
    g_config.issuer = text(edgekit_issuer);
    g_config.audience = text(edgekit_audience);
    g_config.reader_client_id = text(edgekit_reader_client_id);
    g_config.origins[0] = text(edgekit_origin);
    g_config.origin_count = 1;
    g_config.mode = mode;
}

static void apply_time(edgekit_variant variant) {
    g_frame.now_known = variant != EDGEKIT_UNSYNCED;
    g_frame.now_utc = EDGEKIT_NOW;
    if (variant == EDGEKIT_EXPIRED) {
        g_frame.now_utc = EDGEKIT_EXP + 60;
    } else if (variant == EDGEKIT_NOT_YET) {
        g_frame.now_utc = EDGEKIT_NBF - 61;
    } else if (variant == EDGEKIT_DAY_OLD) {
        g_keys.store.fetched_utc = EDGEKIT_NOW - EDGEKIT_DAY - 1;
        g_keys.age_s = EDGEKIT_DAY + 1;
    } else if (variant == EDGEKIT_EMPTY_STORE) {
        g_keys.store.n_keys = 0;
    }
}

static bool apply_config(edgekit_variant variant) {
    if (variant == EDGEKIT_WRONG_ISSUER) {
        g_config.issuer = text(other_issuer);
        return fill_keys(&g_keys, other_host);
    }
    if (variant == EDGEKIT_FOREIGN_KEYS) {
        return fill_keys(&g_keys, other_host);
    }
    if (variant == EDGEKIT_WRONG_AUDIENCE) {
        g_config.audience = text(other_audience);
    } else if (variant == EDGEKIT_NO_READER) {
        g_config.reader_client_id = (core_str_t){"", 0};
    } else if (variant == EDGEKIT_NO_STORE) {
        g_config.keys_context = NULL;
    }
    return true;
}

bool edgekit_setup(edgekit_variant variant, uint8_t mode) {
    memset(&g_frame, 0, sizeof g_frame);
    fill_rows();
    fill_config(mode);
    if (!fill_keys(&g_keys, edgekit_issuer_host) || !apply_config(variant)) {
        return false;
    }
    apply_time(variant);
    g_frame.bytes = g_read;
    g_frame.capacity = EDGEKIT_READ_BYTES;
    return true;
}

edge_access_config *edgekit_config(void) {
    return &g_config;
}

signin_store *edgekit_keys(void) {
    return &g_keys;
}

endpoints_rows *edgekit_rows(void) {
    return &g_rows;
}

edge_frame *edgekit_frame(void) {
    return &g_frame;
}

edge_out *edgekit_out(void) {
    g_out = (edge_out){g_event, EDGEKIT_EVENT_BYTES, 0};
    return &g_out;
}

const unsigned char *edgekit_event(void) {
    return g_event;
}

edge_rc edgekit_run(edgekit_outcome *outcome) {
    edge_out *out = edgekit_out();
    edge_rc returned;
    memset(g_event, 0, sizeof g_event);
    returned = edge_access_frame(&g_config, &g_frame, edgekit_conn, out);
    if (!edgekit_read(g_event, out->len, returned, outcome)) {
        memset(outcome, 0xFF, sizeof outcome->check);
    }
    return returned;
}

bool edgekit_contains(const unsigned char *bytes, size_t len, core_str_t needle) {
    return needle.len > 0 && core_str_find((core_str_t){(const char *)bytes, len}, needle) != CORE_NPOS;
}

bool edgekit_zero(const unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}
