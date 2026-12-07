#ifndef LIB_DRV_HTTPS_TESTS_FIXTURE_H
#define LIB_DRV_HTTPS_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/https/https.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum { DESK = 0, FIRST = 0, SECOND = 1, FX_SUBSYSTEMS = 2 };

enum {
    FIRST_REQUEST = EV_SCOPE_KINDS + 0,
    FIRST_ANSWERED = EV_SCOPE_KINDS + 1,
    FIRST_STORED = EV_SCOPE_KINDS + 2,
    SECOND_REQUEST = 2 * EV_SCOPE_KINDS + 0,
    SECOND_ANSWERED = 2 * EV_SCOPE_KINDS + 1,
    SECOND_STORED = 2 * EV_SCOPE_KINDS + 2,
    STRAY_REQUEST = 3 * EV_SCOPE_KINDS + 0
};

enum {
    FX_INBOX_INPUTS = 2,
    FX_STEP_BYTES = 4 * EV_MAX_EVENT_BYTES,
    FX_INBOX_BYTES = 4 * EV_MAX_EVENT_BYTES,
    FX_WALL_SECONDS = 1800000000,
    FX_CLOCK_START_MS = 7000,
    FX_ANSWERS_KEPT = 16,
    FX_LINES_BYTES = 8192,
    FX_WIRE_BYTES = 2 * CRED_BODY_MAX,
    FX_TEMPLATE_BYTES = 2 * CRED_BODY_MAX,
    FX_PAYLOAD_BYTES = HTTPS_REQUEST_MAX
};

typedef struct fx_payload {
    uint32_t len;
    _Alignas(8) unsigned char bytes[FX_PAYLOAD_BYTES];
} fx_payload;

typedef struct fx_book {
    uint64_t answered;
    uint64_t stored;
    io_blob_stored last_stored;
    fx_payload last;
} fx_book;

typedef struct fx_script {
    https_outcome outcome;
    uint16_t status;
    uint8_t exchanged;
    uint8_t reserved;
    uint32_t retry_after_s;
    uint32_t advance_ms;
    const unsigned char *body;
    size_t body_len;
    size_t claimed_len;
} fx_script;

typedef struct fx_seen {
    uint32_t exchanges;
    uint64_t deadline_ms;
    uint64_t started_ms;
    size_t capacity;
    uint32_t index_keys;
    uint8_t index_state;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t authorization;
    core_str_t body;
} fx_seen;

typedef struct fx_call {
    uint64_t go_seq;
    uint32_t budget_ms;
    uint32_t answer_max;
    uint8_t to_blob;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} fx_call;

typedef struct fx_template {
    unsigned char bytes[FX_TEMPLATE_BYTES];
    core_buf_t buf;
    cred_writer writer;
} fx_template;

extern https fx_driver;
extern blobs https_fx_store;
extern secrets fx_secrets;
extern evhost https_fx_host;
extern simclock_t https_fx_clock;
extern simfs_t https_fx_event_fs;
extern simfs_t https_fx_blob_fs;
extern fx_book fx_books[FX_SUBSYSTEMS];
extern fx_script fx_next;
extern fx_seen fx_wire;
typedef void (*fx_answer_seen)(uint8_t subsystem, const unsigned char *payload, uint32_t len);

extern https_kinds https_fx_kinds[HTTPS_SYSTEMS];
extern fx_answer_seen fx_on_answer;
extern uint16_t https_fx_kind_count;

extern const ev_application https_fx_application;

void fx_books_reset(void);
bool https_fx_start(void);
bool fx_start_with(const char *credentials);
https_config https_fx_config(void);
https_transport https_fx_transport(void);
void fx_transport_set(https_transport transport);
drv https_fx_port(void);
bool fx_load(const char *credentials);
bool https_fx_run(void);
void https_fx_turn(void);
uint32_t https_fx_queued(void);
uint64_t https_fx_starts(void);

bool fx_take(uint16_t kind, const fx_call *call, bool again);
bool fx_take_bytes(uint16_t kind, const unsigned char *bytes, uint32_t len, bool again);
uint32_t https_fx_request(const fx_call *call, unsigned char *into);
fx_call fx_get(const char *host, uint64_t go_seq);
bool https_fx_serve(const fx_call *call, const fx_script *script);
bool fx_answer_is(uint8_t subsystem, uint8_t outcome, uint8_t exchanged);
const outcall_answered *https_fx_answer(uint8_t subsystem);
core_str_t fx_answer_tail(uint8_t subsystem);

core_str_t https_fx_text(const char *text);
fx_script fx_ok(uint16_t status, const char *body);
fx_script fx_bytes(uint16_t status, const unsigned char *body, size_t len);

void fx_template_begin(fx_template *built);
core_str_t fx_template_end(fx_template *built);
core_str_t fx_literal(fx_template *built, const char *text);
core_str_t fx_secret(fx_template *built, const char *name);
core_str_t fx_taken(fx_template *built, const char *name);

void fx_lines_begin(void);
const char *fx_lines_end(void);
void https_fx_say(void *context, bool error, core_str_t line);

bool fx_holds_run(const unsigned char *area, size_t len, core_str_t secret);
bool fx_logged(core_str_t secret);
bool fx_driver_holds(core_str_t secret);
bool fx_index_zero(void);
bool fx_work_zero(void);
uint32_t fx_blob_files(void);
void https_fx_save(void);
void https_fx_restore(void);
bool fx_stored_holds(core_str_t secret);

#endif
