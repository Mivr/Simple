#include <string.h>

#include "systems/club/root/app/app.h"
#include "systems/club/root/app/src/internal.h"
#include "systems/club/root/app/src/registry.h"

static const char k_log_name[] = "club.dlog";
static const char k_server_name[] = "simple-club";
static const char k_server_version[] = "0.2.0";
static const char k_instructions[] =
    "Runs one venue: its events, people, staff, money, point of sale, bank, supplier invoices, notifications and "
    "more, some of it mirrored from outside systems. Each tool covers one area: call it with action, which names "
    "what to do, and that action's arguments; the tool's description lists its actions. Each area says whether its "
    "changes are immediate or wait for an outside system. Times are the venue's local time unless a tool says "
    "otherwise.";
static const char k_no_module[] = "none";

core_str_t app_log_name(void) {
    return (core_str_t){k_log_name, sizeof k_log_name - 1u};
}

static app_rc_t open_hub(app_t *a) {
    if (hub_open(&a->hub_, app_modules, app_n_modules, a->slices_, sizeof a->slices_, &a->hub_report_) != HUB_OK) {
        return APP_E_HUB;
    }
    return core_arena_init(&a->arena_, a->arena_mem_, sizeof a->arena_mem_) ? APP_OK : APP_E_RUNTIME;
}

static bool replay_one(void *ctx, const ev_t *e) {
    app_t *a = ctx;
    return hub_replay(&a->hub_, e) == HUB_OK;
}

static app_rc_t app_rc_of(dlog_rc_t rc) {
    switch (rc) {
    case DLOG_OK:
        return APP_OK;
    case DLOG_IO:
        return APP_E_IO;
    case DLOG_ARG:
        return APP_E_REPLAY;
    case DLOG_CORRUPT:
    case DLOG_SEQ:
        return APP_E_CORRUPT;
    }
    return APP_E_CORRUPT;
}

static app_rc_t replay(app_t *a, ports_kfs_t fs, app_replay_t *replayed) {
    dlog_rc_t rc = dlog_open(&a->dlog_, fs, app_log_name(), 1, a->io_, sizeof a->io_, replay_one, a,
                             &replayed->events, &replayed->torn_bytes);
    a->fs_ = fs;
    return app_rc_of(rc);
}

static void set_server(app_t *a, const core_str_t *origins, size_t n_origins) {
    for (size_t i = 0; i < n_origins; i++) {
        a->origins_[i] = origins[i];
    }
    a->n_origins_ = n_origins;
    a->server_ = (mcp_server_t){{k_server_name, sizeof k_server_name - 1u},
                                {k_server_version, sizeof k_server_version - 1u},
                                {k_instructions, sizeof k_instructions - 1u},
                                a->toolsets_,
                                a->n_toolsets_,
                                app_admit,
                                a,
                                app_families,
                                app_n_families};
}

static int64_t synced_now(ports_wall_t wall) {
    ports_wall_time_t now = {0, 0};
    if (wall.ops == NULL || wall.ops->now_utc == NULL || wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) {
        return 0;
    }
    return now.sec;
}

static bool origins_valid(const core_str_t *origins, size_t n_origins) {
    if (n_origins > APP_ORIGINS_MAX || (origins == NULL && n_origins > 0)) {
        return false;
    }
    for (size_t i = 0; i < n_origins; i++) {
        if (origins[i].ptr == NULL || origins[i].len == 0) {
            return false;
        }
    }
    return true;
}

static void reset(app_t *a) {
    a->open_ = false;
    a->dead_ = false;
    a->in_call_ = false;
    a->written_ = false;
    a->has_email_ = false;
    a->import_ = NULL;
    a->n_pending_ = 0;
    a->n_toolsets_ = 0;
    a->faults_ = 0;
    a->call_ = (club_call_t){0, 0};
    app_net_reset(a);
    app_access_reset(a);
    memset(&a->hub_report_, 0, sizeof a->hub_report_);
    a->hub_report_.module = HUB_NO_MODULE;
}

static app_rc_t start(app_t *a, ports_kfs_t fs, const core_str_t *origins, size_t n_origins,
                      app_replay_t *replayed) {
    app_rc_t rc = open_hub(a);
    if (rc == APP_OK) {
        rc = app_open_adapters(a);
    }
    if (rc == APP_OK) {
        rc = app_open_access(a);
    }
    if (rc == APP_OK) {
        rc = replay(a, fs, replayed);
    }
    if (rc == APP_OK) {
        rc = app_bind_toolsets(a);
    }
    if (rc == APP_OK) {
        set_server(a, origins, n_origins);
        rc = app_self_test(a);
    }
    return rc;
}

app_rc_t app_open(app_t *a, ports_kfs_t fs, const core_str_t *origins, size_t n_origins, app_replay_t *replayed) {
    app_rc_t rc;
    if (a == NULL || replayed == NULL || fs.ops == NULL || !origins_valid(origins, n_origins)) {
        return APP_E_ARG;
    }
    reset(a);
    *replayed = (app_replay_t){0, 0};
    rc = start(a, fs, origins, n_origins, replayed);
    a->open_ = rc == APP_OK;
    if (a->open_) {
        app_access_start(a, synced_now(a->wall_));
    }
    return rc;
}

app_hub_refusal_t app_hub_refusal(const app_t *a) {
    app_hub_refusal_t r = {HUB_E_ARG, k_no_module};
    if (a == NULL) {
        return r;
    }
    r.rc = a->hub_report_.rc;
    if (a->hub_report_.module < app_n_modules && app_modules[a->hub_report_.module] != NULL) {
        r.module = app_modules[a->hub_report_.module]->name;
    }
    return r;
}

const void *app_slice(const app_t *a, uint8_t slice, size_t *bytes) {
    const void *p = NULL;
    size_t n = 0;
    if (a != NULL && a->open_) {
        p = hub_slice(&a->hub_, slice);
        n = hub_slice_bytes(&a->hub_, slice);
    }
    if (bytes != NULL) {
        *bytes = n;
    }
    return p;
}

bool app_take_fault(app_t *a) {
    bool faulted = a != NULL && a->faults_ > 0;
    if (faulted) {
        a->faults_ = 0;
    }
    return faulted;
}
