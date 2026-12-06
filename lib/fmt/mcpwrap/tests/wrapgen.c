#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/tests/wrapgen.h"

enum { EXTRAS_MOST = 4, LONG_ID_LEAST = 248, LONG_ID_SPREAD = 16, PERCENT = 100 };

typedef struct gen_family {
    const char *name;
    const char *base64;
    const char *actions[3];
    size_t count;
} gen_family;

static const gen_family families[] = {
    {"people", "=?base64?cGVvcGxl?=", {"add", "remove", "rename"}, 3},
    {"calendar", "=?base64?Y2FsZW5kYXI=?=", {"upcoming", "find", "upcoming"}, 2},
    {"sync", "=?base64?c3luYw==?=", {"run", "status", "flood"}, 3},
};

static const char *const other_names[] = {"add_person", "list_events", "get_status", "nothing", "", "People"};
static const char *const scalars[] = {
    "\"plain\"", "\"\"", "\"a\\\"b\\\\c\\/d\"", "\"\\b\\f\\n\\r\\t\"", "\"\\u00e9\\u0000\\u001f\"", "\"\\ud83d\\ude00\"",
    "\"\xc3\xa9\xe6\x97\xa5\"", "\"2031-01-02\"", "\"pos\"", "0", "-0", "7", "-12", "1.50", "1E+2", "-12.5e-3",
    "18446744073709551616", "true", "false", "null"};
static const char *const extra_keys[] = {"name", "email", "person", "date",  "system", "break", "garble",
                                         "size", "fill",  "error",  "note", "k\\u00e9y", "k\\\"q", ""};
static const char *const sizes[] = {"0", "3", "100", "5000", "40000", "-1", "1.5"};
static const char *const fills[] = {"\"a\"", "\"\\n\"", "\"\\\"\"", "\"\xc3\xa9\"", "\"\""};
static const char *const leaf_keys[] = {"\"a\":", "\"b\":", "\"c\":"};
static const char *const methods[] = {"tools/call", "tools/call", "tools/call", "tools/call", "tools/call",
                                      "tools/call", "tools/call", "tools/call", "tools/call", "tools/call",
                                      "tools/call", "tools/call", "tools/call", "tools/call", "tools/list",
                                      "initialize", "ping", "server/discover", "notifications/initialized", "x/y"};
static const char *const versions[] = {"2025-11-25", "2025-06-18", "2025-03-26", "2026-07-28", "1999-01-01", ""};
static const char *const plain_ids[] = {"1", "42", "-7", "0", "-0", "9223372036854775807", "-9223372036854775808",
                                        "\"a\"", "\"r-1\"", "\"\\u00e9\\n\"", "\"\xe6\x97\xa5\"", "null", "1.5",
                                        "1e2", "true", "[1]", "9223372036854775808", "\"\""};
static const char meta_complete[] = "\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\","
                                    "\"io.modelcontextprotocol/clientCapabilities\":{}}";

static size_t count_of_methods(void) { return sizeof methods / sizeof methods[0]; }

static uint64_t next(wrapgen *gen) {
    uint64_t value = (gen->state += 0x9e3779b97f4a7c15u);
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9u;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebu;
    return value ^ (value >> 31);
}

static size_t pick(wrapgen *gen, size_t count) { return (size_t)(next(gen) % count); }

static bool chance(wrapgen *gen, unsigned percent) { return pick(gen, PERCENT) < percent; }

static void put(wrapgen *gen, const char *text) { core_buf_put_str(&gen->body, core_str_from_cstr(text)); }

static void member(wrapgen *gen, bool *first, const char *key) {
    if (!*first) {
        put(gen, ",");
    }
    *first = false;
    put(gen, "\"");
    put(gen, key);
    put(gen, "\":");
}

static void put_scalar(wrapgen *gen) { put(gen, scalars[pick(gen, sizeof scalars / sizeof scalars[0])]); }

static void put_leaf(wrapgen *gen) {
    bool object = chance(gen, 50);
    size_t count = pick(gen, 4);
    put(gen, object ? "{" : "[");
    for (size_t index = 0; index < count; index++) {
        put(gen, index > 0 ? "," : "");
        put(gen, object ? leaf_keys[index % 3] : "");
        put_scalar(gen);
    }
    put(gen, object ? "}" : "]");
}

static void put_value(wrapgen *gen) {
    bool object = chance(gen, 50);
    size_t count = pick(gen, 4);
    if (chance(gen, 55)) {
        put_scalar(gen);
        return;
    }
    put(gen, object ? "{" : "[");
    for (size_t index = 0; index < count; index++) {
        put(gen, index > 0 ? "," : "");
        put(gen, object ? leaf_keys[index % 3] : "");
        if (chance(gen, 40)) {
            put_leaf(gen);
        } else {
            put_scalar(gen);
        }
    }
    put(gen, object ? "}" : "]");
}

static void put_extra_value(wrapgen *gen, size_t key) {
    core_str_t name = core_str_from_cstr(extra_keys[key]);
    if (core_str_eq(name, core_str_from_cstr("break")) || core_str_eq(name, core_str_from_cstr("garble")) ||
        core_str_eq(name, core_str_from_cstr("error"))) {
        put(gen, chance(gen, 60) ? "true" : "false");
    } else if (core_str_eq(name, core_str_from_cstr("size"))) {
        put(gen, sizes[pick(gen, sizeof sizes / sizeof sizes[0])]);
    } else if (core_str_eq(name, core_str_from_cstr("fill"))) {
        put(gen, fills[pick(gen, sizeof fills / sizeof fills[0])]);
    } else {
        put_value(gen);
    }
}

static void put_action(wrapgen *gen, bool *first, const gen_family *family) {
    size_t roll = pick(gen, PERCENT);
    if (roll >= 92) {
        return;
    }
    member(gen, first, "action");
    if (roll < 80) {
        put(gen, "\"");
        put(gen, family->actions[pick(gen, family->count)]);
        put(gen, "\"");
    } else {
        put(gen, roll < 86 ? "\"fly\"" : roll < 89 ? "7" : "null");
    }
}

static void put_arguments(wrapgen *gen, const gen_family *family) {
    bool first = true;
    bool action_first = chance(gen, 50);
    size_t extras = 0;
    put(gen, "{");
    if (action_first) {
        put_action(gen, &first, family);
    }
    for (size_t key = 0; key < sizeof extra_keys / sizeof extra_keys[0] && extras < EXTRAS_MOST; key++) {
        if (chance(gen, 22)) {
            member(gen, &first, extra_keys[key]);
            put_extra_value(gen, key);
            extras++;
        }
    }
    if (!action_first) {
        put_action(gen, &first, family);
    }
    put(gen, "}");
}

static void put_name(wrapgen *gen, bool *first, const gen_family *family) {
    size_t roll = pick(gen, PERCENT);
    if (roll >= 96) {
        return;
    }
    member(gen, first, "name");
    if (roll < 85) {
        put(gen, "\"");
        put(gen, family->name);
        put(gen, "\"");
    } else if (roll < 93) {
        put(gen, "\"");
        put(gen, other_names[pick(gen, sizeof other_names / sizeof other_names[0])]);
        put(gen, "\"");
    } else {
        put(gen, "7");
    }
}

static void put_meta(wrapgen *gen, bool *first, bool modern) {
    size_t roll = pick(gen, PERCENT);
    if (modern && roll < 85) {
        put(gen, *first ? "" : ",");
        put(gen, roll < 80 ? meta_complete : "\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\"}");
        *first = false;
    } else if (!modern && roll < 10) {
        member(gen, first, "_meta");
        put(gen, roll < 7 ? "{\"progressToken\":3}" : "{\"io.modelcontextprotocol/protocolVersion\":\"2025-06-18\"}");
    }
}

static void put_call_params(wrapgen *gen, const gen_family *family, bool modern) {
    bool first = true;
    size_t roll = pick(gen, PERCENT);
    put(gen, "{");
    put_name(gen, &first, family);
    if (roll < 80) {
        member(gen, &first, "arguments");
        put_arguments(gen, family);
    } else if (roll < 92) {
        member(gen, &first, "arguments");
        put(gen, roll < 84 ? "[1]" : roll < 88 ? "null" : "\"x\"");
    }
    put_meta(gen, &first, modern);
    put(gen, "}");
}

static void put_long_id(wrapgen *gen) {
    size_t length = LONG_ID_LEAST + pick(gen, LONG_ID_SPREAD);
    put(gen, "\"");
    for (size_t index = 0; index < length; index++) {
        put(gen, index % 50 == 7 && chance(gen, 30) ? "\\n" : "x");
    }
    put(gen, "\"");
}

static void put_id(wrapgen *gen, bool *first) {
    size_t roll = pick(gen, PERCENT);
    if (roll < 8) {
        return;
    }
    member(gen, first, "id");
    if (roll < 20) {
        put_long_id(gen);
        return;
    }
    put(gen, plain_ids[pick(gen, sizeof plain_ids / sizeof plain_ids[0])]);
}

static void put_params(wrapgen *gen, bool *first, const gen_family *family, bool modern) {
    size_t roll = pick(gen, PERCENT);
    if (core_str_eq(core_str_from_cstr(gen->method), core_str_from_cstr("tools/call")) && roll < 95) {
        member(gen, first, "params");
        put_call_params(gen, family, modern);
    } else if (roll < 40) {
        member(gen, first, "params");
        put(gen, modern && roll < 30 ? "{" : "{\"protocolVersion\":\"2025-06-18\"");
        put(gen, modern && roll < 30 ? meta_complete : "");
        put(gen, "}");
    } else if (roll < 45) {
        member(gen, first, "params");
        put(gen, "[]");
    }
}

static void put_body(wrapgen *gen, const gen_family *family, bool modern) {
    bool first = true;
    put(gen, "{");
    if (chance(gen, 97)) {
        member(gen, &first, "jsonrpc");
        put(gen, chance(gen, 97) ? "\"2.0\"" : "\"1.0\"");
    }
    put_id(gen, &first);
    if (chance(gen, 98)) {
        member(gen, &first, "method");
        put(gen, "\"");
        put(gen, gen->method);
        put(gen, "\"");
    }
    put_params(gen, &first, family, modern);
    put(gen, "}");
}

static const char *name_header(wrapgen *gen, const gen_family *family) {
    size_t roll = pick(gen, PERCENT);
    if (roll < 60) {
        return family->name;
    }
    if (roll < 80) {
        return family->base64;
    }
    return roll < 90 ? "calendar" : NULL;
}

static void put_headers(wrapgen *gen, const gen_family *family, bool modern) {
    size_t roll = pick(gen, PERCENT);
    gen->request.protocol_version = (core_str_t){NULL, 0};
    gen->request.method = (core_str_t){NULL, 0};
    gen->request.name = (core_str_t){NULL, 0};
    if (modern) {
        gen->request.protocol_version = core_str_from_cstr(versions[3]);
        gen->request.method = core_str_from_cstr(roll < 90 ? gen->method : "tools/list");
        gen->request.name = core_str_from_cstr(name_header(gen, family));
    } else if (roll < 60) {
        size_t chosen = chance(gen, 85) ? pick(gen, 3) : pick(gen, sizeof versions / sizeof versions[0]);
        gen->request.protocol_version = core_str_from_cstr(versions[chosen]);
        gen->request.method = core_str_from_cstr(chance(gen, 30) ? gen->method : NULL);
    }
}

static void mutate(wrapgen *gen) {
    size_t length = core_buf_len(&gen->body);
    size_t roll = pick(gen, PERCENT);
    if (length == 0 || roll >= 7) {
        return;
    }
    if (roll < 4) {
        core_buf_truncate(&gen->body, pick(gen, length));
        return;
    }
    gen->body_storage[pick(gen, length)] = (char)pick(gen, 256);
}

void wrapgen_make(wrapgen *gen, uint64_t seed) {
    const gen_family *family = NULL;
    bool modern = false;
    gen->state = seed;
    family = &families[pick(gen, sizeof families / sizeof families[0])];
    gen->method = methods[pick(gen, count_of_methods())];
    modern = chance(gen, 35);
    if (!core_buf_init(&gen->body, gen->body_storage, sizeof gen->body_storage)) {
        return;
    }
    put_headers(gen, family, modern);
    put_body(gen, family, modern);
    mutate(gen);
    gen->request.body = core_buf_str(&gen->body);
}
