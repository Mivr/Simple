#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/tests/fixture.h"

static const char TOOLS_LIST[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";

typedef struct fix_room {
    evplan_kind kinds[FIX_TABLE_KINDS];
    evplan_ref refs[FIX_TABLE_REFS];
    evplan_instance instances[FIX_TABLE_INSTANCES];
    _Alignas(16) unsigned char scratch[FIX_SCRATCH_BYTES];
    _Alignas(16) unsigned char memory[FIX_MEMORY_BYTES];
} fix_room;

hostsim fix_sim;
root_config fix_root;
root_binding fix_bindings[FIX_BINDINGS];

static fix_room room;
static evhost_config hosting;

static void template_init(void) {
    memset(&hosting, 0, sizeof hosting);
    hosting.application = &fix_application;
    hosting.tables = (evplan_tables){room.kinds, FIX_TABLE_KINDS, room.refs, FIX_TABLE_REFS, room.instances,
                                     FIX_TABLE_INSTANCES};
    hosting.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    hosting.scratch = room.scratch;
    hosting.scratch_bytes = sizeof room.scratch;
    hosting.group_bytes = FIX_STEP_BYTES;
    hosting.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    hosting.block_bytes = FIX_BLOCK_BYTES;
    hosting.group_steps = FIX_GROUP_STEPS;
    hosting.check_states = false;
}

static void bindings_init(void) {
    memset(fix_bindings, 0, sizeof fix_bindings);
    fix_bindings[0] = (root_binding){.system = FIX_FRONT, .kind = FIX_SEND, .driver = ROOT_DRIVER_SOCKET};
    fix_bindings[1] = (root_binding){.system = FIX_FRONT, .kind = FIX_RECEIVED, .driver = ROOT_DRIVER_SOCKET};
    fix_bindings[2] = (root_binding){.system = FIX_FRONT, .kind = FIX_REQUEST, .reply = FIX_ANSWERED,
                                     .driver = ROOT_DRIVER_HTTPS};
    fix_bindings[3] = (root_binding){.system = FIX_FRONT, .kind = FIX_LINE, .driver = ROOT_DRIVER_CONSOLE};
    fix_bindings[4] = (root_binding){.system = FIX_FRONT, .kind = FIX_TICK, .driver = ROOT_DRIVER_CLOCK};
}

static void root_init(void) {
    memset(&fix_root, 0, sizeof fix_root);
    fix_root.host = &hosting;
    fix_root.program = "hostsim";
    fix_root.bindings = fix_bindings;
    fix_root.binding_count = FIX_BINDINGS;
    fix_root.front = FIX_FRONT;
    fix_root.issuer_kind = FIX_ISSUER;
    fix_root.keys_selector = "signin.keys";
    fix_root.endpoints_selector = "desk.table";
}

bool fix_init_with(const hostsim_config *given) {
    hostsim_config config = *given;
    config.root = &fix_root;
    template_init();
    bindings_init();
    root_init();
    if (evhost_memory_bytes(&hosting) > sizeof room.memory) return false;
    return hostsim_init(&fix_sim, &config);
}

bool fix_init(void) {
    hostsim_config config = {.root = &fix_root};
    return fix_init_with(&config);
}

int fix_start(void) {
    return hostsim_start(&fix_sim);
}

static const void *state_named(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&fix_sim, FIX_FRONT, name, &found);
    return found == bytes ? state : NULL;
}

const fix_book *fix_book_of(void) {
    return state_named("desk.book", sizeof(fix_book));
}

const signin_store *fix_keys(void) {
    return state_named("signin.keys", sizeof(signin_store));
}

const signin_pace *fix_pace(void) {
    return state_named("signin.pace", sizeof(signin_pace));
}

const outcall_blobs *fix_blobs(void) {
    return state_named("outcall.blobs", sizeof(outcall_blobs));
}

uint32_t fix_call(uint64_t at_ms, const char *token_name) {
    hostsim_request request = {.body = {TOOLS_LIST, sizeof TOOLS_LIST - 1u}};
    if (token_name != NULL) request.token = hostsim_token(token_name);
    return hostsim_post(&fix_sim, at_ms, &request);
}

bool fix_answer_has(uint32_t client, const char *text) {
    core_str_t answer = hostsim_answer_of(&fix_sim, client);
    return answer.len > 0 && core_str_find(answer, core_str_from_cstr(text)) != CORE_NPOS;
}

typedef struct fix_count {
    uint16_t kind;
    uint32_t count;
} fix_count;

static bool count_kind(void *context, const rawfile_record *record) {
    fix_count *count = context;
    if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) {
        count->count += record->head.kind == count->kind ? 1u : 0u;
    }
    return true;
}

uint32_t fix_kinds_in_file(uint16_t kind) {
    fix_count count = {.kind = kind, .count = 0};
    if (hostsim_records(&fix_sim, count_kind, &count) != RAWFILE_OK) return UINT32_MAX;
    return count.count;
}

bool fix_replays_same(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_replay(&fix_sim, &report) == EVREPLAY_SAME;
}
