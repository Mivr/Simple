#include <string.h>

#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    MEM_BYTES = 1024 * 1024,
    FACTS_CAP = 8192,
    REQUEST_BYTES = 16384,
    BODY_BYTES = 1048576,
    ARENA_BYTES = 65536,
    SESSION_BYTES = 768,
    ROOT_IDS = 0x100
};

ij_pos_t ij_pos;
ij_stats_t ij_stats;

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[MEM_BYTES];
static ev_t g_facts[FACTS_CAP];
static size_t g_n_facts;
static club_net_wanted_t g_queue[IJ_QUEUE_CAP];
static size_t g_queued;
static uint32_t g_run_events;
static _Alignas(64) unsigned char g_session[SESSION_BYTES];
static char g_request[REQUEST_BYTES];
static char g_body[BODY_BYTES];
static _Alignas(64) unsigned char g_arena_mem[ARENA_BYTES];
static ij_config_t g_config;
static const club_module_t *const k_modules[] = {&cal_module, &catalog_module, &sales_module, &icashsync_module};

static bool is_icash(uint16_t type) { return type >= CLUB_BASE_ICASH && type < CLUB_BASE_ICASH + 0x100; }

static bool is_rejection(uint16_t type) {
    return type == CAL_REJECTED || type == POS_REJECTED || type == SALES_REJECTED || type == ICASH_REJECTED;
}

static bool keep_facts(void *ctx, const ev_t *facts, size_t total) {
    (void)ctx;
    for (size_t index = 0; index < total; index++) {
        if (is_icash(facts[index].h.type)) ij_stats.icash_facts++;
        if (is_rejection(facts[index].h.type)) ij_stats.rejections++;
        if (g_n_facts < FACTS_CAP) g_facts[g_n_facts++] = facts[index];
    }
    return true;
}

static void keep_signal(void *ctx, const ev_t *signal) {
    club_net_wanted_t wanted;
    (void)ctx;
    if (signal->h.type == ICASH_REJECTED) ij_stats.rejections++;
    if (is_icash(signal->h.type) || signal->h.type == CLUB_NET_WANTED) g_run_events++;
    if (signal->h.type != CLUB_NET_WANTED) return;
    memcpy(&wanted, signal->p.b, sizeof wanted);
    for (size_t index = 0; index < g_queued; index++) {
        if (g_queue[index].adapter == wanted.adapter) ij_stats.second_wanted++;
    }
    if (g_queued < IJ_QUEUE_CAP) g_queue[g_queued++] = wanted;
}

static const hub_out_t k_out = {NULL, keep_facts, keep_signal};

static hub_rc_t run(const ev_t *input) {
    hub_rc_t result;
    g_run_events = 0;
    result = hub_run(&g_hub, input, &k_out, NULL);
    if (result != HUB_OK) ij_stats.failed_runs++;
    if (g_run_events > ij_stats.most_events) ij_stats.most_events = g_run_events;
    return result;
}

hub_rc_t ij_command(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) return HUB_E_TYPE;
    return run(&event);
}

bool ij_open(ij_config_t config) {
    size_t total = sizeof k_modules / sizeof k_modules[0];
    memset(&ij_pos, 0, sizeof ij_pos);
    memset(&ij_stats, 0, sizeof ij_stats);
    memset(g_session, 0, sizeof g_session);
    g_n_facts = 0;
    g_queued = 0;
    g_config = config;
    return icash_adapter.session_bytes <= SESSION_BYTES && hub_memory_bytes(k_modules, total) <= MEM_BYTES &&
           hub_open(&g_hub, k_modules, total, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

bool ij_restart(void) {
    size_t total = sizeof k_modules / sizeof k_modules[0];
    memset(g_session, 0, sizeof g_session);
    g_queued = 0;
    if (g_n_facts >= FACTS_CAP || hub_open(&g_hub, k_modules, total, g_mem, sizeof g_mem, NULL) != HUB_OK) {
        return false;
    }
    for (size_t index = 0; index < g_n_facts; index++) {
        if (hub_replay(&g_hub, &g_facts[index]) != HUB_OK) return false;
    }
    return true;
}

core_str_t ij_config_get(void *ctx, core_str_t key) {
    (void)ctx;
    if (g_config == IJ_CONFIG_NO_KEY && core_str_eq(key, core_str_from_cstr("ICASH_KEY"))) return (core_str_t){NULL, 0};
    return ij_config_value(key);
}

static bool run_command(void *ctx, const ev_t *command) {
    hub_rc_t result;
    (void)ctx;
    if (command == NULL || (command->h.type >= CLUB_BASE_ROOT && command->h.type < CLUB_BASE_ROOT + ROOT_IDS)) {
        ij_stats.failed_commands++;
        return false;
    }
    result = run(command);
    if (result != HUB_OK && result != HUB_E_FAULT) {
        ij_stats.failed_commands++;
        return false;
    }
    ij_stats.commands++;
    return true;
}

static uint8_t outcome_of(const club_net_wanted_t *wanted, const ij_answer_t *answer, club_net_done_t *done) {
    core_arena_t arena;
    uint32_t before = ij_stats.commands;
    club_commands_t commands = {NULL, run_command};
    club_net_outcome_t outcome;
    if (!answer->delivered) return CLUB_NET_TIMEOUT;
    if (!core_arena_init(&arena, g_arena_mem, sizeof g_arena_mem)) return CLUB_NET_BAD_ANSWER;
    outcome = icash_adapter.parse(g_session, wanted, answer->status, (core_str_t){g_body, answer->body_len}, &arena,
                                  &commands, done->arg);
    done->commands = ij_stats.commands - before;
    memset(g_body, 0, answer->body_len);
    return (uint8_t)outcome;
}

static void start_done(const club_net_wanted_t *wanted, club_net_done_t *done) {
    memset(done, 0, sizeof *done);
    done->call = wanted->call;
    done->op = wanted->op;
    done->adapter = wanted->adapter;
    done->outcome = CLUB_NET_REFUSED;
}

static void execute(const club_net_wanted_t *wanted, int64_t now_utc) {
    static ev_t event;
    static club_net_done_t done;
    static club_request_t request;
    club_slices_t slices = hub_slices(&g_hub);
    club_config_t config = {NULL, ij_config_get};
    core_buf_t scratch;
    ij_answer_t answer;
    start_done(wanted, &done);
    memset(&request, 0, sizeof request);
    ij_stats.builds++;
    if (core_buf_init(&scratch, g_request, sizeof g_request) &&
        icash_adapter.build(g_session, &config, &slices, wanted, &scratch, &request) && request.host.len > 0) {
        answer = ij_serve(&request, g_body, sizeof g_body);
        done.http_status = answer.delivered ? answer.status : 0;
        done.retry_after_s = answer.retry_after_s;
        done.outcome = outcome_of(wanted, &answer, &done);
    } else {
        ij_stats.refused_builds++;
    }
    memset(g_request, 0, sizeof g_request);
    ij_stats.last_outcome = done.outcome;
    done.now_utc = now_utc;
    if (ev_put(&event, hub_type(&g_hub, CLUB_NET_DONE), &done, sizeof done)) (void)run(&event);
}

static size_t drain(int64_t now_utc) {
    size_t calls = 0;
    while (g_queued > 0) {
        club_net_wanted_t wanted = g_queue[0];
        g_queued--;
        memmove(g_queue, g_queue + 1, g_queued * sizeof g_queue[0]);
        if (++calls > IJ_CHAIN_MAX) {
            ij_stats.storms++;
            g_queued = 0;
            return calls;
        }
        execute(&wanted, now_utc);
    }
    return calls;
}

size_t ij_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, (uint64_t)now_utc * 1000u};
    (void)ij_command(CLUB_TICK, &tick, sizeof tick);
    return drain(now_utc);
}

size_t ij_ticks(int64_t from_utc, int64_t to_utc) {
    size_t calls = 0;
    for (int64_t now = from_utc; now < to_utc; now++) calls += ij_tick(now);
    return calls;
}

void ij_sync_now(void) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = CLUB_ADAPTER_ICASH;
    (void)ij_command(CLUB_SYNC_NOW, &now, sizeof now);
}

size_t ij_facts(void) { return g_n_facts; }

bool ij_quiet(void) {
    return ij_stats.icash_facts == 0 && ij_stats.rejections == 0 && ij_stats.failed_runs == 0 &&
           ij_stats.failed_commands == 0 && ij_stats.second_wanted == 0 && ij_stats.storms == 0 &&
           ij_stats.most_events <= ICASH_MAX_EMIT && ij_pos.trap_calls == 0;
}

const icash_slice_t *ij_sync(void) { return hub_slice(&g_hub, ICASH_SLICE); }

const pos_slice_t *ij_catalog(void) { return hub_slice(&g_hub, CLUB_SLICE_POS); }

const sales_slice_t *ij_sales(void) { return hub_slice(&g_hub, SALES_SLICE); }

uint16_t ij_last_rejection(void) {
    pos_rejected_t rejected;
    for (size_t index = g_n_facts; index > 0; index--) {
        if (g_facts[index - 1u].h.type != POS_REJECTED) continue;
        memcpy(&rejected, g_facts[index - 1u].p.b, sizeof rejected);
        return rejected.reason;
    }
    return 0;
}

size_t ij_facts_between(uint16_t first, uint16_t last) {
    size_t count = 0;
    for (size_t index = 0; index < g_n_facts; index++) {
        if (g_facts[index].h.type >= first && g_facts[index].h.type <= last) count++;
    }
    return count;
}

size_t ij_facts_of(uint16_t type) {
    size_t count = 0;
    for (size_t index = 0; index < g_n_facts; index++) {
        if (g_facts[index].h.type == type) count++;
    }
    return count;
}
