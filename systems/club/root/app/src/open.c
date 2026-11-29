#include <string.h>

#include "lib/rt/rxindex/rxindex.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/src/internal.h"

static const char k_log_name[] = "club.dlog";
static const char k_server_name[] = "simple-club";
static const char k_server_version[] = "0.1.0";
static const char k_instructions[] =
    "Lists the upcoming public events of one venue, and every time it gives is in UTC.";

static const uint16_t k_commands[] = {CAL_PUT_EVENT, CAL_PUT_NAME, CAL_PUT_SLUG, CAL_PUT_BRAND, CAL_DROP_EVENT};
static const uint16_t k_facts[] = {CAL_EVENT_SET,     CAL_EVENT_NAMED,   CAL_EVENT_SLUGGED,
                                   CAL_BRAND_SET,     CAL_EVENT_REMOVED, CAL_REJECTED};
static const uint8_t k_reads[] = {0};
static const rx_fold_desc_t k_folds[] = {{0, k_facts, 6, cal_fold, "cal"}};
static const rx_reactor_desc_t k_reactors[] = {
    {k_commands, 5, k_reads, 1, k_facts, 6, 1, 1, cal_import_react, "cal_import"}};

core_str_t app_log_name(void) {
    return (core_str_t){k_log_name, sizeof k_log_name - 1u};
}

bool app_step(app_t *a, const ev_t *e) {
    return rx_push(&a->rx_, e) && rx_step(&a->rx_, &a->fx_) && a->fx_.flags == 0;
}

static app_rc_t check_wiring(app_t *a) {
    rxwire_report_t report;
    if (cal_n_types > RXW_MAX_TYPES) {
        return APP_E_WIRING;
    }
    a->wiring_ = (rx_wiring_t){cal_types, (uint16_t)cal_n_types, k_folds, 1, k_reactors, 1, 1};
    if (rxwire_validate(&a->wiring_, &report) != RXW_OK) {
        return APP_E_WIRING;
    }
    return rxwire_index_bytes(&a->wiring_) <= sizeof a->index_ ? APP_OK : APP_E_WIRING;
}

static app_rc_t start_runtime(app_t *a) {
    rx_config_t cfg;
    app_rc_t rc = check_wiring(a);
    if (rc != APP_OK) {
        return rc;
    }
    memset(&a->cal_, 0, sizeof a->cal_);
    a->slice_ = (rx_slice_t){&a->cal_, sizeof a->cal_};
    cfg = (rx_config_t){.wiring = &a->wiring_,
                        .slices = &a->slice_,
                        .n_slices = 1,
                        .queue = a->queue_,
                        .qcap = 1,
                        .log_storage = a->log_,
                        .log_cap = APP_LOG_CAP,
                        .index_storage = a->index_,
                        .index_cap = sizeof a->index_,
                        .scratch = &a->scratch_,
                        .scratch_cap = sizeof a->scratch_};
    if (!rx_init(&a->rx_, &cfg) || !core_arena_init(&a->arena_, a->arena_mem_, sizeof a->arena_mem_)) {
        return APP_E_RUNTIME;
    }
    return APP_OK;
}

static bool replay_one(void *ctx, const ev_t *e) {
    app_t *a = ctx;
    return app_step(a, e) && a->fx_.n == 0;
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
    a->tool_ctx_ = (caltool_ctx_t){&a->cal_, 0};
    a->toolset_ = (mcp_toolset_t){caltool_tools, caltool_n_tools, &a->tool_ctx_};
    a->server_ = (mcp_server_t){{k_server_name, sizeof k_server_name - 1u},
                                {k_server_version, sizeof k_server_version - 1u},
                                {k_instructions, sizeof k_instructions - 1u},
                                &a->toolset_,
                                1,
                                NULL,
                                NULL};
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

app_rc_t app_open(app_t *a, ports_kfs_t fs, const core_str_t *origins, size_t n_origins, app_replay_t *replayed) {
    app_rc_t rc;
    if (a == NULL || replayed == NULL || fs.ops == NULL || !origins_valid(origins, n_origins)) {
        return APP_E_ARG;
    }
    a->open_ = false;
    *replayed = (app_replay_t){0, 0};
    rc = start_runtime(a);
    if (rc == APP_OK) {
        rc = replay(a, fs, replayed);
    }
    if (rc != APP_OK) {
        return rc;
    }
    set_server(a, origins, n_origins);
    a->open_ = true;
    return APP_OK;
}
