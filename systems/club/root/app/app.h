#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/base/kit/kit.h"

enum {
    APP_ORIGINS_MAX = 8,
    APP_REQUEST_BODY_MAX = 65536,
    APP_INBOX_CAP = 2 * HTTPSRV_MAX_HEAD + APP_REQUEST_BODY_MAX,
    APP_TEXT_CAP = 32768,
    APP_BODY_CAP = 262144,
    APP_OUTBOX_CAP = APP_BODY_CAP + 1024,
    APP_ARENA_CAP = 1048576,
    APP_IO_BYTES = 24960,
    APP_SLICE_BYTES = 16777216,
    APP_TOOLCTX_BYTES = 16384,
    APP_TOOLSETS_MAX = 16,
    APP_TOOLS_MAX = 64,
    APP_EMAIL_MAX = 254,
    APP_BATCH_MAX = 256,
    APP_BATCH_BYTES = APP_BATCH_MAX * DLOG_REC_BYTES
};

_Static_assert(APP_IO_BYTES % sizeof(ev_t) == 0, "the import reads whole command records");
_Static_assert(APP_IO_BYTES % DLOG_REC_BYTES == 0, "the replay reads whole log records");
_Static_assert(APP_BATCH_MAX >= 1 + RX_EFFECTS_CAP, "one instant and its CLUB_CALLED fit one batch");

typedef enum {
    APP_OK = 0,
    APP_E_ARG,
    APP_E_WIRING,
    APP_E_RUNTIME,
    APP_E_IO,
    APP_E_CORRUPT,
    APP_E_REPLAY,
    APP_E_NOT_FOUND,
    APP_E_NAME,
    APP_E_FORMAT,
    APP_E_LOG,
    APP_E_HUB,
    APP_E_BIND,
    APP_E_TOOLS
} app_rc_t;

typedef struct {
    uint64_t events;
    uint64_t torn_bytes;
} app_replay_t;

typedef struct {
    uint64_t commands;
    uint64_t facts;
    uint64_t rejected;
} app_import_t;

typedef enum { APP_NEED_MORE = 0, APP_ANSWER, APP_REFUSE, APP_STOP } app_serve_t;

typedef struct {
    hub_rc_t rc;
    const char *module;
} app_hub_refusal_t;

typedef struct {
    hub_t hub_;
    hub_report_t hub_report_;
    hub_sink_t sink_;
    club_call_t call_;
    club_env_t env_;
    dlog_t dlog_;
    ports_kfs_t fs_;
    mcp_toolset_t toolsets_[APP_TOOLSETS_MAX];
    size_t n_toolsets_;
    mcp_server_t server_;
    core_str_t origins_[APP_ORIGINS_MAX];
    size_t n_origins_;
    httpsrv_req_t req_;
    core_arena_t arena_;
    app_import_t *import_;
    int64_t now_utc_;
    size_t n_email_;
    size_t n_pending_;
    uint64_t signals_dropped_;
    uint32_t faults_;
    uint32_t corr_;
    uint16_t toolset_;
    uint16_t tool_;
    bool has_email_;
    bool in_call_;
    bool written_;
    bool dead_;
    bool open_;
    ev_t pending_[APP_BATCH_MAX];
    _Alignas(64) unsigned char slices_[APP_SLICE_BYTES];
    _Alignas(64) unsigned char toolctx_[APP_TOOLCTX_BYTES];
    _Alignas(64) unsigned char arena_mem_[APP_ARENA_CAP];
    _Alignas(8) unsigned char io_[APP_IO_BYTES];
    _Alignas(8) unsigned char batch_io_[APP_BATCH_BYTES];
    _Alignas(8) unsigned char claims_[CLAIMS_SCRATCH_BYTES];
    char email_[APP_EMAIL_MAX + 1];
    char inbox_[APP_INBOX_CAP];
    char text_[APP_TEXT_CAP];
    char body_[APP_BODY_CAP];
    char outbox_[APP_OUTBOX_CAP];
} app_t;

app_rc_t app_open(app_t *a, ports_kfs_t fs, const core_str_t *origins, size_t n_origins, app_replay_t *replayed);

app_rc_t app_import(app_t *a, const void *records, size_t len, app_import_t *counts);

app_rc_t app_import_file(app_t *a, core_str_t name, app_import_t *counts);

core_str_t app_log_name(void);

char *app_inbox(app_t *a);

app_serve_t app_serve(app_t *a, size_t len, bool peer_done, ports_wall_t wall, core_str_t *reply);

app_hub_refusal_t app_hub_refusal(const app_t *a);

const void *app_slice(const app_t *a, uint8_t slice, size_t *bytes);

bool app_take_fault(app_t *a);
