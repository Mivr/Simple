#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rx/rx.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/calendar/caltool/caltool.h"

enum {
    APP_ORIGINS_MAX = 8,
    APP_REQUEST_BODY_MAX = 65536,
    APP_INBOX_CAP = 2 * HTTPSRV_MAX_HEAD + APP_REQUEST_BODY_MAX,
    APP_TEXT_CAP = 32768,
    APP_BODY_CAP = 262144,
    APP_OUTBOX_CAP = APP_BODY_CAP + 1024,
    APP_ARENA_CAP = 1048576,
    APP_IO_BYTES = 24960,
    APP_LOG_CAP = 64,
    APP_INDEX_WORDS = 32
};

_Static_assert(APP_IO_BYTES % sizeof(ev_t) == 0, "the import reads whole command records");
_Static_assert(APP_IO_BYTES % DLOG_REC_BYTES == 0, "the replay reads whole log records");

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
    APP_E_LOG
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

typedef enum { APP_NEED_MORE = 0, APP_ANSWER, APP_REFUSE } app_serve_t;

typedef struct {
    rx_wiring_t wiring_;
    rx_slice_t slice_;
    rx_t rx_;
    rx_effects_t fx_;
    ev_t queue_[1];
    ev_t log_[APP_LOG_CAP];
    uint64_t index_[APP_INDEX_WORDS];
    cal_slice_t cal_;
    cal_slice_t undo_;
    cal_slice_t scratch_;
    dlog_t dlog_;
    ports_kfs_t fs_;
    caltool_ctx_t tool_ctx_;
    mcp_toolset_t toolset_;
    mcp_server_t server_;
    core_str_t origins_[APP_ORIGINS_MAX];
    size_t n_origins_;
    httpsrv_req_t req_;
    core_arena_t arena_;
    bool open_;
    _Alignas(64) unsigned char arena_mem_[APP_ARENA_CAP];
    _Alignas(8) unsigned char io_[APP_IO_BYTES];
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
