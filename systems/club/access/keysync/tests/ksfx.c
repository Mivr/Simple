#include "systems/club/access/keysync/tests/ksfx.h"

#include <string.h>

enum { MEM_BYTES = 256, FACTS_CAP = 16 };

static hub_t g_hub;
_Alignas(HUB_SLICE_ALIGN) static uint8_t g_mem[MEM_BYTES];
static ev_t g_facts[FACTS_CAP];
static ev_t g_signals[KSFX_SIGNALS_CAP];
static hub_memlog_t g_log;
static size_t g_facts_seen;

static const ev_type_t *row(uint16_t id) {
    const ev_type_t *own = keysync_type(id);
    if (own != NULL) {
        return own;
    }
    for (size_t at = 0; at < club_root_n_types; at++) {
        if (club_root_types[at].id == id) {
            return &club_root_types[at];
        }
    }
    return NULL;
}

ev_t ksfx_event(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (!ev_put(&e, row(type), payload, n)) {
        memset(&e, 0, sizeof e);
    }
    return e;
}

hub_rc_t ksfx_open(void) {
    const club_module_t *modules[] = {&keysync_module};
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = FACTS_CAP;
    g_log.signals = g_signals;
    g_log.signals_cap = KSFX_SIGNALS_CAP;
    g_facts_seen = 0;
    return hub_open(&g_hub, modules, 1, g_mem, sizeof g_mem, NULL);
}

const keysync_slice_t *ksfx_slice(void) { return hub_slice(&g_hub, CLUB_SLICE_ACCESS); }

hub_rc_t ksfx_run(const ev_t *input) {
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    hub_rc_t rc;
    g_log.n_signals = 0;
    rc = hub_run(&g_hub, input, &out, &ran);
    g_facts_seen += ran.facts;
    return rc;
}

size_t ksfx_n_signals(void) { return g_log.n_signals; }

const ev_t *ksfx_signal(size_t at) { return at < ksfx_n_signals() ? &g_signals[at] : NULL; }

size_t ksfx_count(uint16_t type) {
    size_t n = 0;
    for (size_t at = 0; at < ksfx_n_signals(); at++) {
        n += ksfx_signal(at)->h.type == type;
    }
    return n;
}

size_t ksfx_facts_seen(void) { return g_facts_seen + g_log.n_facts; }

size_t ksfx_signals_lost(void) { return g_log.signals_lost; }

hub_rc_t ksfx_replay_log(void) { return hub_memlog_replay(&g_hub, &g_log); }

ev_t ksfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    return ksfx_event(CLUB_TICK, &tick, sizeof tick);
}

ev_t ksfx_sync_now(uint8_t adapter) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = adapter;
    return ksfx_event(CLUB_SYNC_NOW, &now, sizeof now);
}

ev_t ksfx_wanted(int64_t now_utc, uint8_t reason) {
    keysync_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.now_utc = now_utc;
    wanted.reason = reason;
    return ksfx_event(KEYSYNC_WANTED, &wanted, sizeof wanted);
}

ev_t ksfx_done(uint32_t call, uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, int64_t now_utc) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = call;
    done.op = 1;
    done.adapter = CLUB_ADAPTER_ACCESS;
    done.outcome = outcome;
    done.http_status = http_status;
    done.retry_after_s = retry_after_s;
    done.now_utc = now_utc;
    done.arg[0] = outcome == CLUB_NET_OK ? 2 : 0;
    return ksfx_event(CLUB_NET_DONE, &done, sizeof done);
}

hub_rc_t ksfx_tick_at(int64_t now_utc) {
    ev_t tick = ksfx_tick(now_utc);
    return ksfx_run(&tick);
}

hub_rc_t ksfx_want_at(int64_t now_utc, uint8_t reason) {
    ev_t wanted = ksfx_wanted(now_utc, reason);
    return ksfx_run(&wanted);
}

hub_rc_t ksfx_answer(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, int64_t now_utc) {
    ev_t done = ksfx_done(ksfx_slice()->in_flight, outcome, http_status, retry_after_s, now_utc);
    return ksfx_run(&done);
}

static bool find(uint16_t type, void *out, size_t n) {
    for (size_t at = 0; at < ksfx_n_signals(); at++) {
        if (ksfx_signal(at)->h.type == type) {
            return ev_get(ksfx_signal(at), row(type), out, n);
        }
    }
    return false;
}

bool ksfx_started(keysync_started_t *out) { return find(KEYSYNC_STARTED, out, sizeof *out); }

bool ksfx_ended(keysync_ended_t *out) { return find(KEYSYNC_ENDED, out, sizeof *out); }

bool ksfx_net_wanted(club_net_wanted_t *out) { return find(CLUB_NET_WANTED, out, sizeof *out); }

size_t ksfx_react(const keysync_slice_t *s, const ev_t *input, ev_t *out, uint8_t cap) {
    const void *slices[] = {s};
    rx_emit_t emit = {out, 0, cap};
    keysync_react(slices, input, &emit);
    return emit.n;
}

static bool note_start(const ksfx_plan_t *plan, int64_t now_utc, int64_t *starts, size_t cap, size_t *n) {
    uint16_t http_status = plan->outcome == CLUB_NET_OK ? 200 : 503;
    if (ksfx_count(KEYSYNC_STARTED) == 0) {
        return true;
    }
    if (*n < cap) {
        starts[*n] = now_utc;
    }
    (*n)++;
    return ksfx_answer(plan->outcome, http_status, plan->retry_after_s, now_utc) == HUB_OK;
}

static bool want_storm(const ksfx_plan_t *plan, int64_t now_utc, int64_t *starts, size_t cap, size_t *n) {
    for (size_t k = 0; k < plan->wanted_per_s; k++) {
        if (ksfx_want_at(now_utc, KEYSYNC_REASON_UNKNOWN_KEY) != HUB_OK || !note_start(plan, now_utc, starts, cap, n)) {
            return false;
        }
    }
    return true;
}

size_t ksfx_simulate(const ksfx_plan_t *plan, int64_t *starts, size_t cap) {
    size_t n = 0;
    for (int64_t now = plan->from_utc; now <= plan->to_utc; now++) {
        bool ok = ksfx_tick_at(now) == HUB_OK && note_start(plan, now, starts, cap, &n);
        if (!ok || !want_storm(plan, now, starts, cap, &n)) {
            return SIZE_MAX;
        }
    }
    return n;
}
