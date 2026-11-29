#include "lib/base/core/buf.h"
#include "systems/club/root/clubd/src/internal.h"

static const char k_log_stop[] = "clubd: appending to the event log failed; stopping so that a restart replays the log";
static const char k_fault[] = "clubd: a module emitted more than it declared";
static const char k_bad_import[] = "clubd: ignored an import request that is not \"<nonce> <FILE>\"";
static const char k_stale_import[] = "clubd: ignored an import request older than 300 s";
static const char k_import_io[] = "clubd: an import request could not be handled: a disk read or write failed";

void clubd_say(const clubd_say_t *say, bool error, const char *text) {
    if (say->line != NULL) {
        say->line(say->ctx, error, core_str_from_cstr(text));
    }
}

clubd_exit_t clubd_fail(const clubd_say_t *say, const char *what, const char *why) {
    char mem[CLUBD_LINE_CAP];
    core_buf_t b;
    if (core_buf_init(&b, mem, sizeof mem)) {
        core_buf_put_str(&b, core_str_from_cstr("clubd: "));
        core_buf_put_str(&b, core_str_from_cstr(what));
        core_buf_put_str(&b, core_str_from_cstr(": "));
        core_buf_put_str(&b, core_str_from_cstr(why));
        clubd_say(say, true, core_buf_cstr(&b));
    }
    return CLUBD_EXIT_FAIL;
}

static void say_app_line(void *ctx, core_str_t text) {
    const clubd_say_t *say = ctx;
    if (say->line != NULL) {
        say->line(say->ctx, true, text);
    }
}

void clubd_loop_init(clubd_loop_t *l, app_t *app, plis_t *lis, ports_clock_t mono, ports_wall_t wall,
                     clubd_say_t say) {
    *l = (clubd_loop_t){app, lis, mono, wall, say, 0};
    app_use_log(app, (app_log_t){&l->say, say_app_line});
}

static uint64_t now_ms(const clubd_loop_t *l) {
    return l->mono.ops->now_ms(l->mono.ctx);
}

static bool wall_now(const clubd_loop_t *l, int64_t *now_utc) {
    ports_wall_time_t t = {0, 0};
    if (l->wall.ops == NULL || l->wall.ops->now_utc(l->wall.ctx, &t) != PORTS_WALL_OK) {
        return false;
    }
    *now_utc = t.sec;
    return true;
}

static clubd_exit_t stop(const clubd_loop_t *l) {
    clubd_say(&l->say, true, k_log_stop);
    return CLUBD_EXIT_LOG;
}

static void report_notes(clubd_loop_t *l) {
    uint8_t adapter = 0;
    while (app_take_second_call(l->app, &adapter)) {
        char mem[CLUBD_LINE_CAP];
        core_buf_t b;
        if (core_buf_init(&b, mem, sizeof mem)) {
            core_buf_put_str(&b, core_str_from_cstr("clubd: adapter "));
            core_buf_put_u64(&b, adapter);
            core_buf_put_str(&b, core_str_from_cstr(" asked for a second call"));
            clubd_say(&l->say, true, core_buf_cstr(&b));
        }
    }
    if (app_take_fault(l->app)) {
        clubd_say(&l->say, true, k_fault);
    }
}

static clubd_exit_t tick(clubd_loop_t *l, bool periodic) {
    int64_t now_utc = 0;
    uint64_t now = now_ms(l);
    if ((periodic && now < l->next_tick_ms) || !wall_now(l, &now_utc)) {
        return CLUBD_RUNNING;
    }
    if (periodic) {
        l->next_tick_ms = now + APP_TICK_MS;
    }
    return app_tick(l->app, now_utc, now) == APP_E_LOG ? stop(l) : CLUBD_RUNNING;
}

static uint32_t wait_ms(const clubd_loop_t *l) {
    int64_t now_utc = 0;
    uint64_t now = now_ms(l);
    if (app_net_pending(l->app)) {
        return 0;
    }
    if (!wall_now(l, &now_utc)) {
        return CLUBD_WAIT_MS;
    }
    if (now >= l->next_tick_ms) {
        return 0;
    }
    return l->next_tick_ms - now < CLUBD_WAIT_MS ? (uint32_t)(l->next_tick_ms - now) : CLUBD_WAIT_MS;
}

static clubd_exit_t serve_one(clubd_loop_t *l) {
    uint32_t conn = 0;
    app_serve_t s;
    bool closed;
    if (plis_accept(l->lis, &conn) != PLIS_OK) {
        return CLUBD_RUNNING;
    }
    s = clubd_serve_conn(l, conn);
    closed = plis_close_conn(l->lis, conn) == PLIS_OK;
    report_notes(l);
    if (s == APP_STOP) {
        return stop(l);
    }
    if (!closed) {
        return clubd_fail(&l->say, "closing a connection failed", "the listener is broken");
    }
    return app_wrote(l->app) ? tick(l, false) : CLUBD_RUNNING;
}

static clubd_exit_t poll_import(clubd_loop_t *l) {
    app_rc_t rc = app_import_poll(l->app, now_ms(l));
    report_notes(l);
    if (rc == APP_E_LOG) {
        return stop(l);
    }
    if (rc == APP_E_FORMAT || rc == APP_E_STALE || rc == APP_E_IO) {
        clubd_say(&l->say, true, rc == APP_E_FORMAT ? k_bad_import : rc == APP_E_STALE ? k_stale_import : k_import_io);
    }
    return CLUBD_RUNNING;
}

static clubd_exit_t net_turn(clubd_loop_t *l) {
    app_rc_t rc = APP_OK;
    if (app_net_pending(l->app)) {
        rc = app_net_turn(l->app, l->mono, l->wall);
    }
    report_notes(l);
    return rc == APP_E_LOG ? stop(l) : CLUBD_RUNNING;
}

clubd_exit_t clubd_turn(clubd_loop_t *l) {
    plis_rc_t rc = plis_wait(l->lis, wait_ms(l));
    clubd_exit_t code = CLUBD_RUNNING;
    if (rc == PLIS_NET || rc == PLIS_ARG) {
        return clubd_fail(&l->say, "waiting for connections failed", "the listener is broken");
    }
    if (rc == PLIS_OK) {
        code = serve_one(l);
    }
    if (code == CLUBD_RUNNING) {
        code = tick(l, true);
    }
    if (code == CLUBD_RUNNING) {
        code = poll_import(l);
    }
    return code == CLUBD_RUNNING ? net_turn(l) : code;
}

clubd_exit_t clubd_start(clubd_loop_t *l) {
    clubd_exit_t code = CLUBD_RUNNING;
    for (size_t i = 0; i < APP_ADAPTERS_MAX && code == CLUBD_RUNNING && app_net_pending(l->app); i++) {
        code = net_turn(l);
    }
    return code;
}

clubd_exit_t clubd_serve(clubd_loop_t *l) {
    clubd_exit_t code = clubd_start(l);
    while (code == CLUBD_RUNNING) {
        code = clubd_turn(l);
    }
    return code;
}
