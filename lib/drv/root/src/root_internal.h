#ifndef LIB_DRV_ROOT_SRC_ROOT_INTERNAL_H
#define LIB_DRV_ROOT_SRC_ROOT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/https/https.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/root/root.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/socket/socket.h"
#include "lib/edge/access/access.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum { ROOT_EXIT_OK = 0, ROOT_EXIT_FAILED = 1, ROOT_EXIT_USAGE = 2, ROOT_EXIT_HOST = 3, ROOT_GOING = -1 };

enum {
    ROOT_ORIGINS = 8,
    ROOT_WORD_MAX = 4096,
    ROOT_PATH_BYTES = ROOT_WORD_MAX + 32,
    ROOT_LINE_BYTES = ROOT_WORD_MAX + 1024,
    ROOT_WHY_BYTES = 8192,
    ROOT_PROBLEM_BYTES = 256,
    ROOT_ISSUER_BYTES = 264,
    ROOT_REFUSAL_LIMIT = 8,
    ROOT_START_EXCHANGES = 4,
    ROOT_START_TURNS = 256,
    ROOT_LOW_SPACE_EVERY_MS = 60000,
    ROOT_LOCK_DEADLINE = 1,
    ROOT_MODE_ENFORCE = 1,
    ROOT_MODE_LOG = 2
};

enum { ROOT_SLOT_CONSOLE = 0, ROOT_SLOT_BLOBS, ROOT_SLOT_HTTPS, ROOT_SLOT_DROP, ROOT_SLOT_SOCKET, ROOT_SLOTS };

enum { ROOT_PLACE_DATA = 1, ROOT_PLACE_BLOBS, ROOT_PLACE_CREDENTIALS };

typedef struct root_words {
    int count;
    char **words;
} root_words;

typedef struct root_args {
    const char *dir;
    core_str_t credentials;
    uint16_t port;
    uint8_t origin_count;
    uint8_t reserved[5];
    core_str_t origins[ROOT_ORIGINS];
} root_args;

typedef struct root_world {
    void *context;
    bool (*open)(void *context, uint8_t place, const char *path, ports_kfs_t *files);
    void (*say)(void *context, bool error, core_str_t line);
    bool (*stopping)(void *context);
    ports_clock_t mono;
    ports_wall_t wall;
    ports_random_t random;
    ports_lock_t lock;
    plis_t *listener;
    https_transport transport;
} root_world;

typedef struct root_console {
    const root_world *world;
} root_console;

typedef struct root_counter {
    https_transport inner;
    uint32_t exchanges;
    uint32_t reserved;
} root_counter;

typedef struct root_hold {
    ports_lock_t inner;
} root_hold;

typedef struct root_access {
    char issuer[EDGETOKEN_ISSUER_MAX];
    char audience[EDGETOKEN_AUDIENCE_MAX];
    char reader[EDGETOKEN_CLIENT_ID_BYTES];
    core_str_t host;
    const char *keys_selector;
    const char *endpoints_selector;
    uint16_t front;
    uint8_t mode;
    uint8_t reserved[5];
    edge_access_config edge;
} root_access;

typedef struct root_wiring {
    drv drivers[ROOT_SLOTS];
    drv_binding bindings[DRVLOOP_BINDINGS];
    drv_tick ticks[DRVLOOP_TICKS];
    https_kinds calls[HTTPS_SYSTEMS];
    blobs_kinds stores[BLOBS_KINDS];
    sock_kinds sockets;
    uint16_t binding_count;
    uint16_t tick_count;
    uint16_t call_count;
    uint16_t store_count;
} root_wiring;

typedef struct root_memory {
    secrets store;
    evhost host;
    drvloop loop;
    sock sockets;
    https calls;
    blobs stores;
    blobs_windows windows;
    root_console console;
    root_counter counter;
    root_hold hold;
    rawfile_guard guard;
    root_args args;
    root_access access;
    root_wiring wiring;
    evhost_config hosting;
    evhost_report report;
    drv_inlet issuer_inlet;
    ports_kfs_t data;
    ports_kfs_t blob_files;
    uint64_t push_mark;
    uint64_t low_said_ms;
    uint64_t dropped;
    bool low_space;
    bool locked;
    bool listening;
    uint8_t reserved[5];
    _Alignas(8) unsigned char issuer_input[ROOT_ISSUER_BYTES];
    _Alignas(8) unsigned char issuer_held[ROOT_ISSUER_BYTES];
    char path[ROOT_PATH_BYTES];
    char lock_key[ROOT_PATH_BYTES];
    char why[ROOT_WHY_BYTES];
    char problem[ROOT_PROBLEM_BYTES];
    char line[ROOT_LINE_BYTES];
} root_memory;

typedef struct root_job {
    const root_world *world;
    root_memory *memory;
    const root_config *config;
} root_job;

int root_run(const root_world *world, root_memory *memory, const root_config *config, const root_words *words);

bool root_args_parse(const root_words *words, root_args *args);

int root_load(root_job *job);
int root_access_check(root_job *job);
int root_start_check(root_job *job);

const ev_entry *root_entry_of(const ev_system *system, uint16_t kind);
int root_wire(root_job *job);
int root_outlets_bound(root_job *job);
uint64_t root_push_mark(const evhost_config *hosting);

void root_console_init(root_console *console, const root_world *world);
drv root_console_driver(root_console *console);
drv root_drop_driver(uint64_t *dropped);
https_transport root_counter_transport(root_counter *counter, https_transport inner);
ports_lock_t root_hold_port(root_hold *hold, ports_lock_t inner);
int root_drivers_init(root_job *job);

int root_start(root_job *job);
int root_open(root_job *job);
int root_settle(root_job *job);
int root_serve(root_job *job);
int root_turn(root_job *job);
void root_space_note(root_job *job, drvloop_rc result);
const void *root_state_named(root_memory *memory, const char *name, uint32_t bytes);

void root_line_open(root_job *job, core_buf_t *line);
void root_line_put(core_buf_t *line, const char *text);
void root_line_say(root_job *job, core_buf_t *line, bool error);
int root_fail(root_job *job, const char *text);
int root_fail_on(root_job *job, const char *text, core_str_t detail);
void root_say_lines(root_job *job, core_str_t lines);
const char *root_host_rc_name(evhost_rc result);

#endif
