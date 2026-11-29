#include <unistd.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/clubd/clubd.h"

enum { IDLE_WAIT_MS = 60000, REQUEST_MS = 10000, SEND_MS = 10000, DRAIN_MS = 2000, LINE_CAP = 256 };
enum { FD_OUT = 1, FD_ERR = 2, EXIT_OK = 0, EXIT_FAIL = 1, EXIT_USAGE = 2, EXIT_LOG = 3 };

static const char k_log_stop[] = "clubd: appending to the event log failed; stopping so that a restart replays the log\n";
static const char k_fault[] = "clubd: a module emitted more than it declared\n";

typedef struct {
    app_t app;
    clubd_args_t args;
    posix_fs_t fs;
    posix_clock_t clock;
    ports_clock_t mono;
    ports_wall_t wall;
    plis_t lis;
} clubd_t;

typedef struct {
    uint32_t conn;
    size_t len;
    bool peer_done;
    uint64_t deadline;
} clubd_conn_t;

static clubd_t g_clubd;

static const char *const k_app_errors[] = {
    "done",
    "bad arguments",
    "the event wiring is invalid",
    "the event runtime refused to start",
    "a disk read or write failed",
    "the event log is corrupt",
    "the event log does not replay",
    "no such file in the data directory",
    "not a valid file name in the data directory",
    "the file is not a whole number of 96-byte command records",
    "appending to the event log failed",
    "the modules do not compose into one runtime",
    "a tool module could not be bound",
    "the tool list failed its self-test",
};

static void say(int fd, core_str_t text) {
    size_t done = 0;
    while (done < text.len) {
        ssize_t n = write(fd, text.ptr + done, text.len - done);
        if (n <= 0) {
            return;
        }
        done += (size_t)n;
    }
}

static void put(core_buf_t *b, const char *text) {
    core_buf_put_str(b, core_str_from_cstr(text));
}

static int fail_line(const char *what, const char *why) {
    char mem[LINE_CAP];
    core_buf_t b;
    if (core_buf_init(&b, mem, sizeof mem)) {
        put(&b, "clubd: ");
        put(&b, what);
        put(&b, ": ");
        put(&b, why);
        put(&b, "\n");
        say(FD_ERR, core_buf_str(&b));
    }
    return EXIT_FAIL;
}

static const char *app_error(app_rc_t rc) {
    size_t i = (size_t)rc;
    return i < sizeof k_app_errors / sizeof k_app_errors[0] ? k_app_errors[i] : "unknown error";
}

static void say_text(int fd, const char *text, size_t n) {
    say(fd, (core_str_t){text, n});
}

static int fail_hub(const app_t *a) {
    char mem[LINE_CAP];
    core_buf_t b;
    app_hub_refusal_t r = app_hub_refusal(a);
    if (core_buf_init(&b, mem, sizeof mem)) {
        put(&b, "clubd: cannot open the event log: ");
        put(&b, app_error(APP_E_HUB));
        put(&b, ": hub code ");
        core_buf_put_u64(&b, (uint64_t)r.rc);
        put(&b, " in module ");
        put(&b, r.module);
        put(&b, "\n");
        say(FD_ERR, core_buf_str(&b));
    }
    return EXIT_FAIL;
}

static int open_app(clubd_t *c, const clubd_args_t *args, app_replay_t *replayed) {
    app_rc_t rc;
    if (posix_fs_open(&c->fs, &posix_fs_sys_libc, NULL, args->dir, 0700) != PORTS_KFS_OK) {
        return fail_line("cannot open the data directory", args->dir);
    }
    rc = app_open(&c->app, posix_fs_port(&c->fs), args->origins, args->n_origins, replayed);
    if (rc == APP_E_HUB) {
        return fail_hub(&c->app);
    }
    return rc == APP_OK ? EXIT_OK : fail_line("cannot open the event log", app_error(rc));
}

static void put_counts(core_buf_t *b, const app_import_t *n) {
    put(b, "commands ");
    core_buf_put_u64(b, n->commands);
    put(b, ", facts appended ");
    core_buf_put_u64(b, n->facts);
    put(b, ", rejected ");
    core_buf_put_u64(b, n->rejected);
}

static int run_import(clubd_t *c, const clubd_args_t *args) {
    char mem[LINE_CAP];
    core_buf_t b;
    app_import_t counts;
    app_replay_t replayed;
    app_rc_t rc;
    if (open_app(c, args, &replayed) != EXIT_OK) {
        return EXIT_FAIL;
    }
    rc = app_import_file(&c->app, args->file, &counts);
    if (!core_buf_init(&b, mem, sizeof mem)) {
        return EXIT_FAIL;
    }
    put(&b, rc == APP_OK ? "imported: " : "clubd: import stopped: ");
    if (rc != APP_OK) {
        put(&b, app_error(rc));
        put(&b, " after ");
    }
    put_counts(&b, &counts);
    put(&b, "\n");
    say(rc == APP_OK ? FD_OUT : FD_ERR, core_buf_str(&b));
    if (rc == APP_E_LOG) {
        return EXIT_LOG;
    }
    return rc == APP_OK ? EXIT_OK : EXIT_FAIL;
}

static uint64_t now_ms(const clubd_t *c) {
    return c->mono.ops->now_ms(c->mono.ctx);
}

static bool wait_conn_until(clubd_t *c, uint32_t conn, plis_want_t want, uint64_t deadline) {
    uint64_t now = now_ms(c);
    return now < deadline && plis_wait_conn(&c->lis, conn, want, (uint32_t)(deadline - now)) != PLIS_NET;
}

static bool read_more(clubd_t *c, clubd_conn_t *k) {
    char *in = app_inbox(&c->app);
    while (wait_conn_until(c, k->conn, PLIS_READABLE, k->deadline)) {
        size_t n = 0;
        plis_rc_t rc = plis_recv(&c->lis, k->conn, in + k->len, APP_INBOX_CAP - k->len, &n);
        if (rc == PLIS_OK) {
            k->peer_done = n == 0;
            k->len += n;
            return true;
        }
        if (rc != PLIS_AGAIN) {
            return false;
        }
    }
    return false;
}

static void send_all(clubd_t *c, uint32_t conn, core_str_t reply) {
    uint64_t deadline = now_ms(c) + SEND_MS;
    size_t done = 0;
    while (done < reply.len && wait_conn_until(c, conn, PLIS_WRITABLE, deadline)) {
        size_t n = 0;
        plis_rc_t rc = plis_send(&c->lis, conn, reply.ptr + done, reply.len - done, &n);
        if (rc == PLIS_OK) {
            done += n;
        } else if (rc != PLIS_AGAIN) {
            return;
        }
    }
}

static void drain(clubd_t *c, uint32_t conn) {
    uint64_t deadline = now_ms(c) + DRAIN_MS;
    char *in = app_inbox(&c->app);
    while (wait_conn_until(c, conn, PLIS_READABLE, deadline)) {
        size_t n = 0;
        plis_rc_t rc = plis_recv(&c->lis, conn, in, APP_INBOX_CAP, &n);
        if ((rc == PLIS_OK && n == 0) || (rc != PLIS_OK && rc != PLIS_AGAIN)) {
            return;
        }
    }
}

static app_serve_t serve_conn(clubd_t *c, uint32_t conn) {
    clubd_conn_t k = {conn, 0, false, now_ms(c) + REQUEST_MS};
    core_str_t reply = {NULL, 0};
    app_serve_t s;
    while ((s = app_serve(&c->app, k.len, k.peer_done, c->wall, &reply)) == APP_NEED_MORE) {
        if (!read_more(c, &k)) {
            return APP_NEED_MORE;
        }
    }
    send_all(c, conn, reply);
    if (s == APP_REFUSE && !k.peer_done) {
        drain(c, conn);
    }
    return s;
}

static int serve_one(clubd_t *c, uint32_t conn) {
    app_serve_t s = serve_conn(c, conn);
    bool closed = plis_close_conn(&c->lis, conn) == PLIS_OK;
    if (app_take_fault(&c->app)) {
        say_text(FD_ERR, k_fault, sizeof k_fault - 1u);
    }
    if (s == APP_STOP) {
        say_text(FD_ERR, k_log_stop, sizeof k_log_stop - 1u);
        return EXIT_LOG;
    }
    return closed ? EXIT_OK : fail_line("closing a connection failed", "the listener is broken");
}

static int serve_forever(clubd_t *c) {
    for (;;) {
        uint32_t conn = 0;
        plis_rc_t rc = plis_wait(&c->lis, IDLE_WAIT_MS);
        int code = EXIT_OK;
        if (rc == PLIS_NET || rc == PLIS_ARG) {
            return fail_line("waiting for connections failed", "the listener is broken");
        }
        if (rc == PLIS_OK && plis_accept(&c->lis, &conn) == PLIS_OK) {
            code = serve_one(c, conn);
        }
        if (code != EXIT_OK) {
            return code;
        }
    }
}

static int say_serving(uint16_t port, const app_replay_t *replayed) {
    char mem[LINE_CAP];
    core_buf_t b;
    if (!core_buf_init(&b, mem, sizeof mem)) {
        return EXIT_FAIL;
    }
    put(&b, "serving http://127.0.0.1:");
    core_buf_put_u64(&b, port);
    put(&b, "/mcp, events replayed ");
    core_buf_put_u64(&b, replayed->events);
    put(&b, ", torn bytes cut ");
    core_buf_put_u64(&b, replayed->torn_bytes);
    put(&b, "\n");
    say(FD_OUT, core_buf_str(&b));
    return EXIT_OK;
}

static int run_serve(clubd_t *c, const clubd_args_t *args) {
    app_replay_t replayed;
    uint16_t port = args->port;
    plis_rc_t rc;
    if (open_app(c, args, &replayed) != EXIT_OK) {
        return EXIT_FAIL;
    }
    if (!posix_clock_init_real(&c->clock) || !plis_init_real(&c->lis)) {
        return fail_line("cannot start", "the clock or the listener did not initialise");
    }
    c->mono = posix_clock_port(&c->clock);
    c->wall = posix_wall_port(&c->clock);
    rc = plis_listen(&c->lis, &port);
    if (rc != PLIS_OK) {
        return fail_line("cannot listen on 127.0.0.1", rc == PLIS_INUSE ? "the port is in use" : "the bind failed");
    }
    return say_serving(port, &replayed) == EXIT_OK ? serve_forever(c) : EXIT_FAIL;
}

int main(int argc, char **argv) {
    static const char usage[] = "usage: clubd serve --dir D --port P [--origin O]... | clubd import --dir D FILE\n";
    clubd_mode_t mode = clubd_parse_args(argc, (const char *const *)argv, &g_clubd.args);
    if (mode == CLUBD_SERVE) {
        return run_serve(&g_clubd, &g_clubd.args);
    }
    if (mode == CLUBD_IMPORT) {
        return run_import(&g_clubd, &g_clubd.args);
    }
    say(FD_ERR, (core_str_t){usage, sizeof usage - 1u});
    return EXIT_USAGE;
}
