#ifndef CLUB_APP_NETFX_H
#define CLUB_APP_NETFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/root/app/app.h"

enum {
    FXN_PULL_ID = 21,
    FXN_PUSH_ID = 22,
    FXN_UNKNOWN_ID = 99,
    FXN_SCRIPT_MAX = 16,
    FXN_RECORDS_CAP = 512,
    FXN_TICK_RING = 32,
    FXN_PULL_SESSION_BYTES = 100,
    FXN_PUSH_SESSION_BYTES = 64,
    FXN_SLICE_PROBE = 44,
    FXN_SLICE_RECORDS = 48,
    FXN_PUT = 0x0D00,
    FXN_STORED = 0x0D40,
    FXN_REJECTED = 0x0D41,
    FXN_ASK = 0x0C00,
    FXN_NOTE = 0x0C01,
    FXN_NOTED = 0x0C40,
    FXN_TICKED = 0x0C80,
    FXN_ENDED = 0x0C81
};

typedef enum {
    FXN_OP_PAGE = 1,
    FXN_OP_POST = 2,
    FXN_OP_REFUSE = 3,
    FXN_OP_EMPTY_HOST = 4,
    FXN_OP_JUNK = 5,
    FXN_OP_SECRET_BODY = 6
} fxn_op_t;

typedef struct {
    uint32_t id;
    uint32_t value;
} fxn_record_t;

typedef struct {
    uint32_t n_stored;
    uint32_t n_rejected;
    uint32_t values[FXN_RECORDS_CAP];
} fxn_records_slice_t;

typedef struct {
    uint64_t ticks;
    int64_t last_now_utc;
    uint64_t tick_mono[FXN_TICK_RING];
    uint32_t n_done[3];
    uint32_t reserved;
    club_net_done_t last_done[3];
} fxn_probe_slice_t;

typedef struct {
    app_https_rc_t rc;
    uint16_t status;
    const char *body;
    size_t body_len;
    uint64_t takes_ms;
} fxn_answer_t;

typedef struct {
    char method[16];
    char host[128];
    char path[256];
    char content_type[64];
    char authorization[128];
    char body[4096];
    size_t body_len;
    bool authorized;
    bool bearer;
    const char *authorization_at;
    size_t authorization_len;
    const char *body_at;
    uint64_t deadline_ms;
    uint64_t now_ms;
} fxn_seen_t;

extern club_module_t fxn_records_module;
extern club_module_t fxn_probe_module;
extern club_toolset_t fxn_toolset;
extern club_adapter_t fxn_pull_adapter;
extern club_adapter_t fxn_push_adapter;

void fxn_reset(void);
void fxn_script(const fxn_answer_t *answers, size_t n);
void fxn_script_retry_after(size_t answer, uint32_t seconds);
void fxn_reset_keys(void);
void fxn_record_authorization_presence_only(bool presence_only);
void fxn_keys_answer(app_https_rc_t rc, uint16_t status, const char *body);
size_t fxn_key_fetches(void);
const fxn_seen_t *fxn_key_seen(void);
void fxn_during_exchange(void (*during)(void *ctx), void *ctx);
bool fxn_take_keys(app_t *a);
size_t fxn_calls(void);
bool fxn_overcalled(void);
const fxn_seen_t *fxn_seen(size_t i);
app_https_t fxn_https(void);
void *fxn_session_seen(size_t adapter_index);

ev_t fxn_ask(uint8_t adapter, uint16_t op, uint32_t call, uint32_t deadline_ms, uint32_t page);
ev_t fxn_note(uint8_t adapter, uint16_t op, uint32_t call);
ev_t fxn_put(uint32_t id, uint32_t value);
bool fxn_run(app_t *a, const ev_t *command);

const fxn_probe_slice_t *fxn_probe(const app_t *a);
const fxn_records_slice_t *fxn_records(const app_t *a);
const club_net_done_t *fxn_last_done(const app_t *a, uint8_t adapter);
uint32_t fxn_done_count(const app_t *a, uint8_t adapter);
size_t fxn_page_body(char *out, size_t cap, uint32_t first_id, uint32_t n, uint32_t next_page);

#endif
