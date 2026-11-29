#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

enum {
    MEM_BYTES = 1024 * 1024,
    FACTS_CAP = 8192,
    REQUEST_BYTES = 16384,
    BODY_BYTES = 1048576,
    ARENA_BYTES = 65536,
    SESSION_BYTES = 768,
    ROOT_IDS = 0x100
};

dj_site_t dj_site;
dj_stats_t dj_stats;

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[MEM_BYTES];
static ev_t g_facts[FACTS_CAP];
static size_t g_n_facts;
static club_net_wanted_t g_queue[DJ_QUEUE_CAP];
static size_t g_queued;
static uint32_t g_run_events;
static _Alignas(64) unsigned char g_session[SESSION_BYTES];
static char g_request[REQUEST_BYTES];
static char g_body[BODY_BYTES];
static _Alignas(64) unsigned char g_arena_mem[ARENA_BYTES];
static dj_config_t g_config;
static const club_module_t *const k_modules[] = {&cal_module, &resv_module, &d1sync_module};

static bool is_d1(uint16_t type) { return type >= CLUB_BASE_D1 && type < CLUB_BASE_D1 + 0x100; }

static bool keep_facts(void *ctx, const ev_t *facts, size_t total) {
    (void)ctx;
    for (size_t index = 0; index < total; index++) {
        if (is_d1(facts[index].h.type)) dj_stats.d1_facts++;
        if (facts[index].h.type == CAL_REJECTED || facts[index].h.type == RESV_REJECTED) dj_stats.rejections++;
        if (g_n_facts < FACTS_CAP) g_facts[g_n_facts++] = facts[index];
    }
    return true;
}

static void keep_signal(void *ctx, const ev_t *signal) {
    club_net_wanted_t wanted;
    (void)ctx;
    if (is_d1(signal->h.type) || signal->h.type == CLUB_NET_WANTED) g_run_events++;
    if (signal->h.type != CLUB_NET_WANTED) return;
    memcpy(&wanted, signal->p.b, sizeof wanted);
    for (size_t index = 0; index < g_queued; index++) {
        if (g_queue[index].adapter == wanted.adapter) dj_stats.second_wanted++;
    }
    if (g_queued < DJ_QUEUE_CAP) g_queue[g_queued++] = wanted;
}

static const hub_out_t k_out = {NULL, keep_facts, keep_signal};

static hub_rc_t run(const ev_t *input) {
    hub_rc_t result;
    g_run_events = 0;
    result = hub_run(&g_hub, input, &k_out, NULL);
    if (result != HUB_OK) dj_stats.failed_runs++;
    if (g_run_events > dj_stats.most_events) dj_stats.most_events = g_run_events;
    return result;
}

hub_rc_t dj_command(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) return HUB_E_TYPE;
    return run(&event);
}

bool dj_open(dj_config_t config) {
    size_t total = sizeof k_modules / sizeof k_modules[0];
    memset(&dj_site, 0, sizeof dj_site);
    memset(&dj_stats, 0, sizeof dj_stats);
    memset(g_session, 0, sizeof g_session);
    g_n_facts = 0;
    g_queued = 0;
    g_config = config;
    return d1_adapter.session_bytes <= SESSION_BYTES && hub_memory_bytes(k_modules, total) <= MEM_BYTES &&
           hub_open(&g_hub, k_modules, total, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

core_str_t dj_config_get(void *ctx, core_str_t key) {
    (void)ctx;
    if (g_config == DJ_CONFIG_NO_TOKEN && core_str_eq(key, core_str_from_cstr("D1_TOKEN")))
        return (core_str_t){NULL, 0};
    return dj_config_value(key);
}

static bool run_command(void *ctx, const ev_t *command) {
    hub_rc_t result;
    (void)ctx;
    if (command == NULL || (command->h.type >= CLUB_BASE_ROOT && command->h.type < CLUB_BASE_ROOT + ROOT_IDS)) {
        dj_stats.failed_commands++;
        return false;
    }
    result = run(command);
    if (result != HUB_OK && result != HUB_E_FAULT) {
        dj_stats.failed_commands++;
        return false;
    }
    dj_stats.commands++;
    return true;
}

static uint8_t outcome_of(const club_net_wanted_t *wanted, const dj_answer_t *answer, club_net_done_t *done) {
    core_arena_t arena;
    uint32_t before = dj_stats.commands;
    club_commands_t commands = {NULL, run_command};
    club_net_outcome_t outcome;
    if (!answer->delivered) return CLUB_NET_TIMEOUT;
    if (!core_arena_init(&arena, g_arena_mem, sizeof g_arena_mem)) return CLUB_NET_BAD_ANSWER;
    outcome = d1_adapter.parse(g_session, wanted, answer->status, (core_str_t){g_body, answer->body_len}, &arena,
                               &commands, done->arg);
    done->commands = dj_stats.commands - before;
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
    club_config_t config = {NULL, dj_config_get};
    core_buf_t scratch;
    dj_answer_t answer;
    start_done(wanted, &done);
    memset(&request, 0, sizeof request);
    dj_stats.builds++;
    dj_site.now_utc = now_utc;
    if (core_buf_init(&scratch, g_request, sizeof g_request) &&
        d1_adapter.build(g_session, &config, &slices, wanted, &scratch, &request) && request.host.len > 0) {
        answer = dj_serve(&request, g_body, sizeof g_body);
        done.http_status = answer.delivered ? answer.status : 0;
        done.retry_after_s = answer.retry_after_s;
        done.outcome = outcome_of(wanted, &answer, &done);
    } else {
        dj_stats.refused_builds++;
    }
    memset(g_request, 0, sizeof g_request);
    dj_stats.last_outcome = done.outcome;
    done.now_utc = now_utc;
    if (ev_put(&event, hub_type(&g_hub, CLUB_NET_DONE), &done, sizeof done)) (void)run(&event);
}

static size_t drain(int64_t now_utc) {
    size_t calls = 0;
    while (g_queued > 0) {
        club_net_wanted_t wanted = g_queue[0];
        g_queued--;
        memmove(g_queue, g_queue + 1, g_queued * sizeof g_queue[0]);
        if (++calls > DJ_CHAIN_MAX) {
            dj_stats.storms++;
            g_queued = 0;
            return calls;
        }
        execute(&wanted, now_utc);
    }
    return calls;
}

size_t dj_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, (uint64_t)now_utc * 1000u};
    (void)dj_command(CLUB_TICK, &tick, sizeof tick);
    return drain(now_utc);
}

size_t dj_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s) {
    size_t calls = 0;
    for (int64_t now = from_utc; now < to_utc; now += step_s) calls += dj_tick(now);
    return calls;
}

void dj_sync_now(void) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = CLUB_ADAPTER_D1;
    (void)dj_command(CLUB_SYNC_NOW, &now, sizeof now);
}

size_t dj_facts(void) { return g_n_facts; }

bool dj_quiet(void) {
    return dj_stats.d1_facts == 0 && dj_stats.rejections == 0 && dj_stats.failed_runs == 0 &&
           dj_stats.failed_commands == 0 && dj_stats.second_wanted == 0 && dj_stats.storms == 0 &&
           dj_stats.most_events <= D1SYNC_TICK_MAX_EMIT;
}

const d1sync_slice_t *dj_sync(void) { return hub_slice(&g_hub, CLUB_SLICE_D1); }

const resv_slice_t *dj_resv(void) { return hub_slice(&g_hub, RESV_SLICE_CORE); }

const resv_texts_t *dj_texts(void) { return hub_slice(&g_hub, RESV_SLICE_TEXTS); }

const cal_slice_t *dj_cal(void) { return hub_slice(&g_hub, CLUB_SLICE_CALENDAR); }
