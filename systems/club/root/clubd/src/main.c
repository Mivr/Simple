#include <string.h>
#include <unistd.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/httpsx/httpsx.h"
#include "lib/io/osal/osal.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/clubd/clubd.h"

enum { FD_OUT = 1, FD_ERR = 2, WHY_CAP = 256 };

static const char k_usage[] =
    "usage: clubd serve --dir D --port P [--origin O]... [--credentials PATH] | clubd import --dir D FILE";
static const char k_user_agent[] = "simple-club/0.2";

typedef struct {
    app_t app;
    clubd_args_t args;
    clubd_loop_t loop;
    clubd_client_t client;
    posix_fs_t fs;
    posix_fs_t credentials_fs;
    posix_fs_sys_t credentials_sys;
    posix_clock_t clock;
    plis_t lis;
    ports_mutex_t mutex;
    ports_cond_t cond;
    httpsx_t https;
    _Alignas(16) unsigned char https_heap[HTTPSX_HEAP_BYTES];
    char https_out[HTTPSX_OUT_BYTES];
    char https_in[HTTPSX_IN_BYTES];
    char credentials_dir[CLUBD_ARG_MAX + 1];
    char why[WHY_CAP];
} clubd_t;

static clubd_t g_clubd;

static void say_fd(int fd, core_str_t text) {
    size_t done = 0;
    while (done < text.len) {
        ssize_t n = write(fd, text.ptr + done, text.len - done);
        if (n <= 0) {
            return;
        }
        done += (size_t)n;
    }
}

static void say_line(void *ctx, bool error, core_str_t text) {
    (void)ctx;
    say_fd(error ? FD_ERR : FD_OUT, text);
    say_fd(error ? FD_ERR : FD_OUT, (core_str_t){"\n", 1});
}

static const clubd_say_t k_say = {NULL, say_line};

static clubd_exit_t fail(const char *what, const char *why) {
    char mem[CLUBD_LINE_CAP];
    core_buf_t b;
    if (core_buf_init(&b, mem, sizeof mem)) {
        core_buf_put_str(&b, core_str_from_cstr("clubd: "));
        core_buf_put_str(&b, core_str_from_cstr(what));
        if (why != NULL) {
            core_buf_put_str(&b, core_str_from_cstr(": "));
            core_buf_put_str(&b, core_str_from_cstr(why));
        }
        say_line(NULL, true, core_buf_str(&b));
    }
    return CLUBD_EXIT_FAIL;
}

static clubd_exit_t fail_hub(const app_t *a) {
    char mem[CLUBD_LINE_CAP];
    core_buf_t b;
    app_hub_refusal_t r = app_hub_refusal(a);
    if (core_buf_init(&b, mem, sizeof mem)) {
        core_buf_put_str(&b, core_str_from_cstr("clubd: cannot open the event log: "));
        core_buf_put_str(&b, core_str_from_cstr(app_rc_text(APP_E_HUB)));
        core_buf_put_str(&b, core_str_from_cstr(": hub code "));
        core_buf_put_u64(&b, (uint64_t)r.rc);
        core_buf_put_str(&b, core_str_from_cstr(" in module "));
        core_buf_put_str(&b, core_str_from_cstr(r.module));
        say_line(NULL, true, core_buf_str(&b));
    }
    return CLUBD_EXIT_FAIL;
}

static int64_t refuse_mkdir(void *ctx, const char *path, unsigned mode) {
    (void)ctx;
    (void)path;
    (void)mode;
    return -1;
}

static bool split_path(clubd_t *c, core_str_t path, core_str_t *name) {
    size_t cut = path.len;
    while (cut > 0 && path.ptr[cut - 1u] != '/') {
        cut--;
    }
    *name = (core_str_t){path.ptr + cut, path.len - cut};
    if (cut == 0) {
        memcpy(c->credentials_dir, ".", 2);
    } else {
        size_t dir_len = cut == 1 ? 1u : cut - 1u;
        memcpy(c->credentials_dir, path.ptr, dir_len);
        c->credentials_dir[dir_len] = '\0';
    }
    return name->len > 0;
}

static clubd_exit_t load_credentials(clubd_t *c, core_str_t path) {
    core_str_t name = {NULL, 0};
    core_buf_t why;
    app_rc_t rc;
    if (path.ptr == NULL) {
        return CLUBD_EXIT_OK;
    }
    c->credentials_sys = posix_fs_sys_libc;
    c->credentials_sys.mkdir = refuse_mkdir;
    if (!split_path(c, path, &name) ||
        posix_fs_open(&c->credentials_fs, &c->credentials_sys, NULL, c->credentials_dir, 0700) != PORTS_KFS_OK ||
        !core_buf_init(&why, c->why, sizeof c->why)) {
        posix_fs_close(&c->credentials_fs);
        return fail("cannot read the credentials file", NULL);
    }
    rc = app_load_credentials(&c->app, posix_fs_port(&c->credentials_fs), name, &why);
    posix_fs_close(&c->credentials_fs);
    return rc == APP_OK ? CLUBD_EXIT_OK : fail(core_buf_cstr(&why), NULL);
}

static clubd_exit_t open_app(clubd_t *c, const clubd_args_t *args, app_replay_t *replayed) {
    app_rc_t rc;
    if (posix_fs_open(&c->fs, &posix_fs_sys_libc, NULL, args->dir, 0700) != PORTS_KFS_OK) {
        return fail("cannot open the data directory", args->dir);
    }
    if (load_credentials(c, args->credentials) != CLUBD_EXIT_OK) {
        return CLUBD_EXIT_FAIL;
    }
    app_use_clocks(&c->app, posix_clock_port(&c->clock), posix_wall_port(&c->clock));
    rc = app_open(&c->app, posix_fs_port(&c->fs), args->origins, args->n_origins, replayed);
    if (rc == APP_E_HUB) {
        return fail_hub(&c->app);
    }
    if (rc == APP_E_ACCESS) {
        return fail(app_access_problem_text(app_access_problem(&c->app)), NULL);
    }
    return rc == APP_OK ? CLUBD_EXIT_OK : fail("cannot open the event log", app_rc_text(rc));
}

static app_https_rc_t https_rc(httpsx_rc_t rc) {
    switch (rc) {
    case HTTPSX_OK:
        return APP_HTTPS_OK;
    case HTTPSX_E_UNREACHABLE:
        return APP_HTTPS_UNREACHABLE;
    case HTTPSX_E_TLS:
        return APP_HTTPS_TLS;
    case HTTPSX_E_TIMEOUT:
        return APP_HTTPS_TIMEOUT;
    case HTTPSX_E_TOO_LARGE:
        return APP_HTTPS_TOO_LARGE;
    case HTTPSX_E_BAD_ANSWER:
        return APP_HTTPS_BAD_ANSWER;
    case HTTPSX_E_REQUEST:
        return APP_HTTPS_REFUSED;
    }
    return APP_HTTPS_BAD_ANSWER;
}

static app_https_rc_t https_exchange(void *ctx, const club_request_t *request, uint64_t deadline_ms, char *body,
                                     size_t cap, app_https_answer_t *answer) {
    clubd_t *c = ctx;
    httpsx_request_t rq = {request->method,        request->host,          request->path,
                           request->content_type, request->authorization, request->body};
    httpsx_response_t rs = {0, 0, 0};
    app_https_rc_t rc = https_rc(httpsx_exchange(&c->https, &rq, deadline_ms, body, cap, &rs));
    *answer = (app_https_answer_t){rs.status, rs.body_len, rs.retry_after_s};
    return rc;
}

static bool start_https(clubd_t *c) {
    httpsx_config_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.net = &pnet_sys_libc;
    cfg.clock = posix_clock_port(&c->clock);
    cfg.wall = posix_wall_port(&c->clock);
    cfg.user_agent = (core_str_t){k_user_agent, sizeof k_user_agent - 1u};
    cfg.heap = c->https_heap;
    cfg.heap_size = sizeof c->https_heap;
    cfg.out = c->https_out;
    cfg.out_cap = sizeof c->https_out;
    cfg.in = c->https_in;
    cfg.in_cap = sizeof c->https_in;
    if (!httpsx_init(&c->https, &cfg)) {
        return false;
    }
    app_use_https(&c->app, (app_https_t){c, https_exchange});
    return true;
}

static clubd_exit_t say_serving(uint16_t port, const app_replay_t *replayed) {
    char mem[CLUBD_LINE_CAP];
    core_buf_t b;
    if (!core_buf_init(&b, mem, sizeof mem)) {
        return CLUBD_EXIT_FAIL;
    }
    core_buf_put_str(&b, core_str_from_cstr("serving http://127.0.0.1:"));
    core_buf_put_u64(&b, port);
    core_buf_put_str(&b, core_str_from_cstr("/mcp, events replayed "));
    core_buf_put_u64(&b, replayed->events);
    core_buf_put_str(&b, core_str_from_cstr(", torn bytes cut "));
    core_buf_put_u64(&b, replayed->torn_bytes);
    say_line(NULL, false, core_buf_str(&b));
    return CLUBD_EXIT_OK;
}

static clubd_exit_t run_serve(clubd_t *c, const clubd_args_t *args) {
    app_replay_t replayed;
    uint16_t port = args->port;
    plis_rc_t rc;
    if (!posix_clock_init_real(&c->clock) || !plis_init_real(&c->lis) || !start_https(c)) {
        return fail("cannot start", "the clock, the listener or the HTTPS client did not initialise");
    }
    if (open_app(c, args, &replayed) != CLUBD_EXIT_OK) {
        return CLUBD_EXIT_FAIL;
    }
    rc = plis_listen(&c->lis, &port);
    if (rc != PLIS_OK) {
        return fail("cannot listen on 127.0.0.1", rc == PLIS_INUSE ? "the port is in use" : "the bind failed");
    }
    if (say_serving(port, &replayed) != CLUBD_EXIT_OK) {
        return CLUBD_EXIT_FAIL;
    }
    clubd_loop_init(&c->loop, &c->app, &c->lis, posix_clock_port(&c->clock), posix_wall_port(&c->clock), k_say);
    return clubd_serve(&c->loop);
}

static void wait_until(void *ctx, uint64_t deadline_ms) {
    clubd_t *c = ctx;
    const ports_osal_t *o = osal_port();
    if (o->ops->mutex_lock(o->ctx, &c->mutex) == PORTS_OS_OK) {
        (void)o->ops->cond_wait_until(o->ctx, &c->cond, &c->mutex, deadline_ms);
        (void)o->ops->mutex_unlock(o->ctx, &c->mutex);
    }
}

static clubd_exit_t run_import(clubd_t *c, const clubd_args_t *args) {
    const ports_osal_t *o = osal_port();
    bool inherited = false;
    if (!posix_clock_init_real(&c->clock) || o->ops->mutex_init(o->ctx, &c->mutex, false, &inherited) != PORTS_OS_OK ||
        o->ops->cond_init(o->ctx, &c->cond) != PORTS_OS_OK) {
        return fail("cannot start", "the clock or the timed wait did not initialise");
    }
    if (posix_fs_open(&c->fs, &posix_fs_sys_libc, NULL, args->dir, 0700) != PORTS_KFS_OK) {
        return fail("cannot open the data directory", args->dir);
    }
    c->client.fs = posix_fs_port(&c->fs);
    c->client.mono = posix_clock_port(&c->clock);
    c->client.wait_ctx = c;
    c->client.wait_until = wait_until;
    c->client.say = k_say;
    return clubd_import(&c->client, args->file);
}

int main(int argc, char **argv) {
    clubd_mode_t mode = clubd_parse_args(argc, (const char *const *)argv, &g_clubd.args);
    if (mode == CLUBD_SERVE) {
        return (int)run_serve(&g_clubd, &g_clubd.args);
    }
    if (mode == CLUBD_IMPORT) {
        return (int)run_import(&g_clubd, &g_clubd.args);
    }
    say_line(NULL, true, (core_str_t){k_usage, sizeof k_usage - 1u});
    return CLUBD_EXIT_USAGE;
}
