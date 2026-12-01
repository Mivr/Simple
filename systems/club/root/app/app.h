#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/access/keywire/keywire.h"
#include "systems/club/access/tokencheck/tokencheck.h"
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
    APP_SLICE_BYTES = 33554432,
    APP_TOOLCTX_BYTES = 1048576,
    APP_TOOLSETS_MAX = 16,
    APP_TOOLS_MAX = 128,
    APP_EMAIL_MAX = 254,
    APP_BATCH_MAX = 256,
    APP_BATCH_BYTES = APP_BATCH_MAX * DLOG_REC_BYTES,
    APP_TICK_MS = 1000,
    APP_ADAPTERS_MAX = 4,
    APP_NET_REFUSALS_MAX = 8,
    APP_NOTES_MAX = 8,
    APP_NET_DEADLINE_DEFAULT_MS = 10000,
    APP_NET_DEADLINE_MAX_MS = 15000,
    APP_NET_REQUEST_BYTES = 16384,
    APP_NET_BODY_BYTES = 1048576,
    APP_SESSION_BYTES = 65536,
    APP_CREDENTIALS_BYTES = 16384,
    APP_CREDENTIALS_KEYS = 48,
    APP_CREDENTIAL_KEY_MAX = 64,
    APP_CREDENTIAL_VALUE_MAX = 4096,
    APP_IMPORT_WAIT_MS = 300000,
    APP_IMPORT_POLL_MS = 200,
    APP_IMPORT_REQUEST_MAX = 128,
    APP_IMPORT_LINE_MAX = 320,
    APP_ACCESS_LOG_LINES = 10,
    APP_ACCESS_LOG_WINDOW_MS = 60000,
    APP_ACCESS_LINE_MAX = 768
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
    APP_E_TOOLS,
    APP_E_ADAPTERS,
    APP_E_CREDENTIALS,
    APP_E_STALE,
    APP_E_ACCESS
} app_rc_t;

typedef enum { APP_ACCESS_ENFORCE = 0, APP_ACCESS_LOG } app_access_mode_t;

typedef enum {
    APP_ACCESS_FINE = 0,
    APP_ACCESS_NO_ISSUER,
    APP_ACCESS_NO_AUDIENCE,
    APP_ACCESS_BAD_MODE,
    APP_ACCESS_BAD_ISSUER,
    APP_ACCESS_BAD_AUDIENCE,
    APP_ACCESS_NOT_REGISTERED,
    APP_ACCESS_BAD_READER
} app_access_problem_t;

typedef struct {
    void *ctx;
    void (*line)(void *ctx, core_str_t text);
} app_log_t;

typedef enum {
    APP_HTTPS_OK = 0,
    APP_HTTPS_UNREACHABLE,
    APP_HTTPS_TLS,
    APP_HTTPS_TIMEOUT,
    APP_HTTPS_TOO_LARGE,
    APP_HTTPS_BAD_ANSWER,
    APP_HTTPS_REFUSED
} app_https_rc_t;

typedef struct {
    uint16_t status;
    size_t body_len;
    uint32_t retry_after_s;
} app_https_answer_t;

typedef struct {
    void *ctx;
    app_https_rc_t (*exchange)(void *ctx, const club_request_t *request, uint64_t deadline_ms, char *body,
                               size_t cap, app_https_answer_t *answer);
} app_https_t;

typedef struct {
    uint16_t key_at;
    uint16_t value_at;
    uint16_t value_len;
    uint8_t key_len;
    uint8_t reserved;
} app_credential_t;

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
    uint32_t faults_;
    app_https_t https_;
    app_log_t log_;
    ports_clock_t mono_;
    ports_wall_t wall_;
    tokencheck_config_t access_config_;
    const keywire_store_t *access_keys_;
    const char *access_refusal_;
    uint64_t access_window_ms_;
    uint32_t access_lines_;
    uint32_t access_suppressed_;
    app_access_mode_t access_mode_;
    app_access_problem_t access_problem_;
    bool access_started_;
    tokencheck_result_t result_;
    size_t access_reader_len_;
    size_t session_at_[APP_ADAPTERS_MAX];
    club_net_wanted_t net_queue_[APP_ADAPTERS_MAX];
    size_t n_net_;
    club_net_wanted_t refusals_[APP_NET_REFUSALS_MAX];
    size_t n_refusals_;
    uint8_t notes_[APP_NOTES_MAX];
    size_t n_notes_;
    app_credential_t credentials_at_[APP_CREDENTIALS_KEYS];
    size_t n_credentials_;
    uint8_t net_busy_adapter_;
    bool net_busy_;
    bool wrote_;
    uint32_t corr_;
    uint16_t toolset_;
    uint16_t tool_;
    bool has_email_;
    bool caller_is_reader_;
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
    _Alignas(16) unsigned char check_[TOKENCHECK_SCRATCH_BYTES];
    char email_[APP_EMAIL_MAX + 1];
    char access_issuer_[TOKENCHECK_ISSUER_MAX];
    char access_audience_[TOKENCHECK_AUDIENCE_MAX];
    char access_reader_[TOKENCHECK_CLIENT_ID_BYTES];
    char access_line_[APP_ACCESS_LINE_MAX];
    char inbox_[APP_INBOX_CAP];
    char text_[APP_TEXT_CAP];
    char body_[APP_BODY_CAP];
    char outbox_[APP_OUTBOX_CAP];
    _Alignas(64) unsigned char sessions_[APP_SESSION_BYTES];
    char net_request_[APP_NET_REQUEST_BYTES];
    char net_body_[APP_NET_BODY_BYTES];
    char credentials_[APP_CREDENTIALS_BYTES];
    char import_request_[APP_IMPORT_REQUEST_MAX];
    char import_line_[APP_IMPORT_LINE_MAX];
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

const char *app_rc_text(app_rc_t rc);

app_rc_t app_load_credentials(app_t *a, ports_kfs_t dir, core_str_t name, core_buf_t *why);

void app_forget_credentials(app_t *a);

club_config_t app_config(app_t *a);

void app_use_https(app_t *a, app_https_t https);

app_rc_t app_tick(app_t *a, int64_t now_utc, uint64_t mono_ms);

bool app_wrote(const app_t *a);

bool app_net_pending(const app_t *a);

app_rc_t app_net_turn(app_t *a, ports_clock_t mono, ports_wall_t wall);

bool app_take_second_call(app_t *a, uint8_t *adapter);

core_str_t app_import_request_name(void);

core_str_t app_import_result_name(void);

bool app_import_line(app_rc_t rc, const app_import_t *counts, core_buf_t *out);

app_rc_t app_import_poll(app_t *a, uint64_t now_ms);

void app_use_clocks(app_t *a, ports_clock_t mono, ports_wall_t wall);

void app_use_log(app_t *a, app_log_t log);

app_access_problem_t app_access_problem(const app_t *a);

const char *app_access_problem_text(app_access_problem_t problem);

app_access_mode_t app_access_mode(const app_t *a);
#endif
