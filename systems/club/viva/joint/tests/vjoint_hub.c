#include <string.h>

#include "systems/club/viva/joint/tests/vjoint.h"

enum {
    MEM_BYTES = 3 * 1024 * 1024,
    FACTS_CAP = 16384,
    REQUEST_BYTES = 16384,
    BODY_BYTES = 1048576,
    ARENA_BYTES = 65536,
    TYPE_SPAN = 0x100,
    ROOT_IDS = 0x100
};

vj_viva_t vj_viva;
vj_stats_t vj_stats;

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[MEM_BYTES];
static ev_t g_facts[FACTS_CAP];
static size_t g_n_facts;
static club_net_wanted_t g_queue[VJ_QUEUE_CAP];
static size_t g_queued;
static uint32_t g_run_events;
static viva_session_t g_session;
static char g_request[REQUEST_BYTES];
static char g_body[BODY_BYTES];
static _Alignas(64) unsigned char g_arena_mem[ARENA_BYTES];
static vj_call_t g_calls[VJ_CALLS_CAP];
static size_t g_n_calls;
static int64_t g_last_tick;
static const club_module_t *const k_modules[] = {&cal_module, &cardpay_module, &wallet_module, &alerts_module,
                                                 &vivasync_module};

static bool is_viva(uint16_t type) { return type >= CLUB_BASE_VIVA && type < CLUB_BASE_VIVA + TYPE_SPAN; }

static bool is_rejection(uint16_t type) {
    return type == CAL_REJECTED || type == CARDPAY_REJECTED || type == WALLET_REJECTED || type == NOTIFY_REJECTED;
}

static bool keep_facts(void *ctx, const ev_t *facts, size_t total) {
    (void)ctx;
    for (size_t index = 0; index < total; index++) {
        if (is_viva(facts[index].h.type)) vj_stats.viva_facts++;
        if (is_rejection(facts[index].h.type)) vj_stats.rejections++;
        if (facts[index].h.type == NOTIFY_OPENED) vj_stats.opened++;
        if (g_n_facts < FACTS_CAP) g_facts[g_n_facts++] = facts[index];
    }
    return true;
}

static void queue_wanted(const ev_t *signal) {
    club_net_wanted_t wanted;
    memcpy(&wanted, signal->p.b, sizeof wanted);
    for (size_t index = 0; index < g_queued; index++) {
        if (g_queue[index].adapter == wanted.adapter) vj_stats.second_wanted++;
    }
    if (g_queued < VJ_QUEUE_CAP) g_queue[g_queued++] = wanted;
}

static void keep_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    if (is_viva(signal->h.type) || signal->h.type == CLUB_NET_WANTED || signal->h.type == NOTIFY_RAISE) {
        g_run_events++;
    }
    if (signal->h.type == VIVA_ENDED) memcpy(&vj_stats.last_ended, signal->p.b, sizeof vj_stats.last_ended);
    if (signal->h.type == CLUB_NET_WANTED) queue_wanted(signal);
}

static const hub_out_t k_out = {NULL, keep_facts, keep_signal};

static hub_rc_t run(const ev_t *input) {
    hub_rc_t result;
    g_run_events = 0;
    result = hub_run(&g_hub, input, &k_out, NULL);
    if (result != HUB_OK) vj_stats.failed_runs++;
    if (g_run_events > vj_stats.most_events) vj_stats.most_events = g_run_events;
    return result;
}

hub_rc_t vj_command(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) return HUB_E_TYPE;
    return run(&event);
}

static bool open_hub(void) {
    size_t total = sizeof k_modules / sizeof k_modules[0];
    memset(&g_session, 0, sizeof g_session);
    g_queued = 0;
    return viva_adapter.session_bytes <= sizeof g_session && hub_memory_bytes(k_modules, total) <= MEM_BYTES &&
           hub_open(&g_hub, k_modules, total, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

bool vj_open(void) {
    memset(&vj_viva, 0, sizeof vj_viva);
    memset(&vj_stats, 0, sizeof vj_stats);
    g_n_facts = 0;
    g_n_calls = 0;
    g_last_tick = 0;
    vj_config_reset();
    return open_hub();
}

bool vj_restart(void) {
    if (g_n_facts >= FACTS_CAP || !open_hub()) return false;
    for (size_t index = 0; index < g_n_facts; index++) {
        if (hub_replay(&g_hub, &g_facts[index]) != HUB_OK) return false;
    }
    return true;
}

static bool run_command(void *ctx, const ev_t *command) {
    hub_rc_t result;
    (void)ctx;
    if (command == NULL || (command->h.type >= CLUB_BASE_ROOT && command->h.type < CLUB_BASE_ROOT + ROOT_IDS)) {
        vj_stats.failed_commands++;
        return false;
    }
    result = run(command);
    if (result != HUB_OK) {
        vj_stats.failed_commands++;
        return false;
    }
    vj_stats.commands++;
    return true;
}

static void parse_answer(const club_net_wanted_t *wanted, const vj_answer_t *answer, club_net_done_t *done) {
    core_arena_t arena;
    uint32_t before = vj_stats.commands;
    club_commands_t commands = {NULL, run_command};
    done->http_status = answer->status;
    done->retry_after_s = answer->retry_after_s;
    done->outcome = CLUB_NET_BAD_ANSWER;
    if (core_arena_init(&arena, g_arena_mem, sizeof g_arena_mem)) {
        done->outcome = (uint8_t)viva_adapter.parse(&g_session, wanted, answer->status,
                                                    (core_str_t){g_body, answer->body_len}, &arena, &commands,
                                                    done->arg);
    }
    done->commands = vj_stats.commands - before;
    memset(g_body, 0, answer->body_len);
    memset(g_arena_mem, 0, sizeof g_arena_mem);
}

static bool build(const club_net_wanted_t *wanted, club_request_t *request) {
    club_slices_t slices = hub_slices(&g_hub);
    club_config_t config = {NULL, vj_config_get};
    core_buf_t scratch;
    memset(request, 0, sizeof *request);
    vj_stats.builds++;
    return core_buf_init(&scratch, g_request, sizeof g_request) &&
           viva_adapter.build(&g_session, &config, &slices, wanted, &scratch, request) && request->host.len > 0;
}

static vj_call_t *record(const club_net_wanted_t *wanted, int64_t now_utc) {
    static vj_call_t spare;
    vj_call_t *call = g_n_calls < VJ_CALLS_CAP ? &g_calls[g_n_calls++] : &spare;
    memset(call, 0, sizeof *call);
    call->at_utc = now_utc;
    call->operation = wanted->op;
    return call;
}

static void exchange(const club_net_wanted_t *wanted, const club_request_t *request, int64_t now_utc,
                     vj_call_t *call, club_net_done_t *done) {
    vj_answer_t answer;
    call->built = true;
    call->path = (uint8_t)vj_path_of(request);
    if (call->path == VJ_PATH_OTHER) {
        vj_stats.forbidden_requests++;
        return;
    }
    answer = vj_serve(request, now_utc, g_body, sizeof g_body);
    call->from_utc = answer.from_utc;
    call->to_utc = answer.to_utc;
    call->http_status = answer.status;
    parse_answer(wanted, &answer, done);
}

static void execute(const club_net_wanted_t *wanted, int64_t now_utc) {
    static ev_t event;
    static club_net_done_t done;
    static club_request_t request;
    vj_call_t *call = record(wanted, now_utc);
    memset(&done, 0, sizeof done);
    done.call = wanted->call;
    done.op = wanted->op;
    done.adapter = wanted->adapter;
    done.outcome = CLUB_NET_REFUSED;
    if (build(wanted, &request)) {
        exchange(wanted, &request, now_utc, call, &done);
    } else {
        vj_stats.refused_builds++;
    }
    memset(g_request, 0, sizeof g_request);
    memset(&request, 0, sizeof request);
    call->outcome = done.outcome;
    done.now_utc = now_utc;
    if (ev_put(&event, hub_type(&g_hub, CLUB_NET_DONE), &done, sizeof done)) (void)run(&event);
}

static size_t drain(int64_t now_utc) {
    size_t calls = 0;
    while (g_queued > 0) {
        club_net_wanted_t wanted = g_queue[0];
        g_queued--;
        memmove(g_queue, g_queue + 1, g_queued * sizeof g_queue[0]);
        if (++calls > VJ_CHAIN_MAX) {
            vj_stats.storms++;
            g_queued = 0;
            return calls;
        }
        execute(&wanted, now_utc);
    }
    return calls;
}

size_t vj_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, (uint64_t)now_utc * 1000u};
    g_last_tick = now_utc;
    (void)vj_command(CLUB_TICK, &tick, sizeof tick);
    return drain(now_utc);
}

size_t vj_ticks(int64_t from_utc, int64_t to_utc) {
    size_t calls = 0;
    for (int64_t now = from_utc; now < to_utc; now += VJ_STEP) calls += vj_tick(now);
    return calls;
}

int64_t vj_last_tick(void) { return g_last_tick; }

void vj_sync_now(void) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = CLUB_ADAPTER_VIVA;
    (void)vj_command(CLUB_SYNC_NOW, &now, sizeof now);
}

bool vj_quiet(void) {
    return vj_stats.viva_facts == 0 && vj_stats.rejections == 0 && vj_stats.failed_runs == 0 &&
           vj_stats.failed_commands == 0 && vj_stats.second_wanted == 0 && vj_stats.storms == 0 &&
           vj_stats.forbidden_requests == 0 && vj_viva.bad_requests == 0 &&
           vj_stats.most_events <= VIVA_TICK_MAX_EMIT;
}

size_t vj_facts_of(uint16_t type) {
    size_t count = 0;
    for (size_t index = 0; index < g_n_facts; index++) {
        if (g_facts[index].h.type == type) count++;
    }
    return count;
}

size_t vj_fact_index(uint16_t type) {
    for (size_t index = 0; index < g_n_facts; index++) {
        if (g_facts[index].h.type == type) return index;
    }
    return SIZE_MAX;
}

const viva_slice_t *vj_sync(void) { return hub_slice(&g_hub, VIVA_SLICE); }

const cardpay_slice_t *vj_cardpay(void) { return hub_slice(&g_hub, CARDPAY_SLICE); }

const wallet_slice_t *vj_wallet(void) { return hub_slice(&g_hub, WALLET_SLICE); }

const notify_slice_t *vj_notify(void) { return hub_slice(&g_hub, NOTIFY_SLICE); }

const vj_call_t *vj_call(size_t index) { return index < g_n_calls ? &g_calls[index] : NULL; }

size_t vj_n_calls(void) { return g_n_calls; }
