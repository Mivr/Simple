#ifndef CLUBD_H
#define CLUBD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "systems/club/root/app/app.h"

enum {
    CLUBD_ORIGINS_MAX = 8,
    CLUBD_ARG_MAX = 4096,
    CLUBD_WAIT_MS = 1000,
    CLUBD_REQUEST_MS = 10000,
    CLUBD_SEND_MS = 10000,
    CLUBD_DRAIN_MS = 2000,
    CLUBD_LINE_CAP = 256,
    CLUBD_RESULT_CAP = APP_IMPORT_LINE_MAX + 32
};

typedef enum { CLUBD_USAGE = 0, CLUBD_SERVE, CLUBD_IMPORT } clubd_mode_t;

typedef enum {
    CLUBD_EXIT_OK = 0,
    CLUBD_EXIT_FAIL = 1,
    CLUBD_EXIT_USAGE = 2,
    CLUBD_EXIT_LOG = 3,
    CLUBD_RUNNING = 4
} clubd_exit_t;

typedef struct {
    clubd_mode_t mode;
    const char *dir;
    core_str_t file;
    core_str_t credentials;
    uint16_t port;
    uint8_t n_origins;
    core_str_t origins[CLUBD_ORIGINS_MAX];
} clubd_args_t;

typedef struct {
    void *ctx;
    void (*line)(void *ctx, bool error, core_str_t text);
} clubd_say_t;

typedef struct {
    app_t *app;
    plis_t *lis;
    ports_clock_t mono;
    ports_wall_t wall;
    clubd_say_t say;
    uint64_t next_tick_ms;
} clubd_loop_t;

typedef struct {
    ports_kfs_t fs;
    ports_clock_t mono;
    void *wait_ctx;
    void (*wait_until)(void *ctx, uint64_t deadline_ms);
    clubd_say_t say;
    char request[APP_IMPORT_REQUEST_MAX];
    char result[CLUBD_RESULT_CAP];
} clubd_client_t;

clubd_mode_t clubd_parse_args(int argc, const char *const *argv, clubd_args_t *out);

void clubd_loop_init(clubd_loop_t *l, app_t *app, plis_t *lis, ports_clock_t mono, ports_wall_t wall,
                     clubd_say_t say);

clubd_exit_t clubd_turn(clubd_loop_t *l);

clubd_exit_t clubd_start(clubd_loop_t *l);

clubd_exit_t clubd_serve(clubd_loop_t *l);

clubd_exit_t clubd_import(clubd_client_t *c, core_str_t file);
#endif
