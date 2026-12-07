#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/declare/declare.h"
#include "lib/mod/http/http.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "lib/sim/hostsim/tests/j1.h"

enum {
    GROUP_BYTES = 2097152,
    WINDOW_BYTES = 73728,
    BLOCK_BYTES = 4096,
    GROUP_STEPS = 8,
    MEMORY_BYTES = 8388608,
    PLAN_KINDS = 128,
    PLAN_REFS = 256,
    PLAN_INSTANCES = 24,
    BODY_BYTES = 512
};

typedef union j1_scratch {
    mcpserve_scratch serve;
    reply_scratch reply;
    declare_scratch declare;
    signin_fetch_scratch fetch;
    signin_scratch signin;
    http_route_scratch route;
} j1_scratch;

typedef struct j1_room {
    evplan_kind kinds[PLAN_KINDS];
    evplan_ref refs[PLAN_REFS];
    evplan_instance instances[PLAN_INSTANCES];
    _Alignas(16) j1_scratch scratch;
    _Alignas(16) unsigned char memory[MEMORY_BYTES];
} j1_room;

hostsim j1_sim;
root_config j1_root;

static j1_room room;
static evhost_config hosting;
static char body[BODY_BYTES];

static void template_init(void) {
    memset(&hosting, 0, sizeof hosting);
    hosting.application = &j1_application;
    hosting.tables = (evplan_tables){room.kinds, PLAN_KINDS, room.refs, PLAN_REFS, room.instances, PLAN_INSTANCES};
    hosting.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    hosting.scratch = &room.scratch;
    hosting.scratch_bytes = sizeof room.scratch;
    hosting.group_bytes = GROUP_BYTES;
    hosting.window_bytes = WINDOW_BYTES;
    hosting.block_bytes = BLOCK_BYTES;
    hosting.group_steps = GROUP_STEPS;
}

static void root_init(void) {
    memset(&j1_root, 0, sizeof j1_root);
    j1_root.host = &hosting;
    j1_root.program = "hostsim";
    j1_root.bindings = j1_bindings;
    j1_root.binding_count = J1_BINDINGS;
    j1_root.front = J1_FRONT;
    j1_root.issuer_kind = J1_ISSUER;
    j1_root.keys_selector = "signin.keys";
    j1_root.endpoints_selector = "endpoints.table";
}

bool j1_init(void) {
    hostsim_config config = {.root = &j1_root};
    template_init();
    root_init();
    if (evhost_memory_bytes(&hosting) > sizeof room.memory) return false;
    return hostsim_init(&j1_sim, &config) && hostsim_serve_keys(&j1_sim) == 1;
}

const j1_echo_book *j1_book_of(uint16_t system) {
    uint32_t found = 0;
    const void *state = hostsim_state(&j1_sim, system, "tools.book", &found);
    return found == sizeof(j1_echo_book) ? state : NULL;
}

const endpoints_state *j1_table(void) {
    uint32_t found = 0;
    const void *state = hostsim_state(&j1_sim, J1_FRONT, "endpoints.table", &found);
    return found == sizeof(endpoints_state) ? state : NULL;
}

uint32_t j1_call(const char *family, const char *token_name) {
    core_buf_t text;
    hostsim_request request;
    if (!core_buf_init(&text, body, sizeof body)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":"));
    core_buf_put_str(&text, core_str_from_cstr("{\"name\":\""));
    core_buf_put_str(&text, core_str_from_cstr(family));
    core_buf_put_str(&text, core_str_from_cstr("\",\"arguments\":{\"action\":\"echo\"}}}"));
    if (core_buf_overflow(&text)) return 0;
    request = (hostsim_request){.token = hostsim_token(token_name), .body = core_buf_str(&text)};
    return hostsim_post(&j1_sim, hostsim_now(&j1_sim), &request);
}

typedef struct j1_count {
    uint16_t system;
    uint16_t kind;
    uint32_t count;
} j1_count;

static bool count_kind(void *context, const rawfile_record *record) {
    j1_count *count = context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    count->count += record->system == count->system + 1u && record->head.kind == count->kind ? 1u : 0u;
    return true;
}

uint32_t j1_kinds_in_file(uint16_t system, uint16_t kind) {
    j1_count count = {.system = system, .kind = kind, .count = 0};
    if (hostsim_records(&j1_sim, count_kind, &count) != RAWFILE_OK) return UINT32_MAX;
    return count.count;
}
