#include "systems/club/root/clubd/src/internal.h"

typedef struct {
    uint32_t conn;
    size_t len;
    bool peer_done;
    uint64_t deadline;
} clubd_conn_t;

static uint64_t now_ms(const clubd_loop_t *l) {
    return l->mono.ops->now_ms(l->mono.ctx);
}

static bool wait_conn_until(clubd_loop_t *l, uint32_t conn, plis_want_t want, uint64_t deadline) {
    uint64_t now = now_ms(l);
    return now < deadline && plis_wait_conn(l->lis, conn, want, (uint32_t)(deadline - now)) != PLIS_NET;
}

static bool read_more(clubd_loop_t *l, clubd_conn_t *k) {
    char *in = app_inbox(l->app);
    while (wait_conn_until(l, k->conn, PLIS_READABLE, k->deadline)) {
        size_t n = 0;
        plis_rc_t rc = plis_recv(l->lis, k->conn, in + k->len, APP_INBOX_CAP - k->len, &n);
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

static void send_all(clubd_loop_t *l, uint32_t conn, core_str_t reply) {
    uint64_t deadline = now_ms(l) + CLUBD_SEND_MS;
    size_t done = 0;
    while (done < reply.len && wait_conn_until(l, conn, PLIS_WRITABLE, deadline)) {
        size_t n = 0;
        plis_rc_t rc = plis_send(l->lis, conn, reply.ptr + done, reply.len - done, &n);
        if (rc == PLIS_OK) {
            done += n;
        } else if (rc != PLIS_AGAIN) {
            return;
        }
    }
}

static void drain(clubd_loop_t *l, uint32_t conn) {
    uint64_t deadline = now_ms(l) + CLUBD_DRAIN_MS;
    char *in = app_inbox(l->app);
    while (wait_conn_until(l, conn, PLIS_READABLE, deadline)) {
        size_t n = 0;
        plis_rc_t rc = plis_recv(l->lis, conn, in, APP_INBOX_CAP, &n);
        if ((rc == PLIS_OK && n == 0) || (rc != PLIS_OK && rc != PLIS_AGAIN)) {
            return;
        }
    }
}

app_serve_t clubd_serve_conn(clubd_loop_t *l, uint32_t conn) {
    clubd_conn_t k = {conn, 0, false, now_ms(l) + CLUBD_REQUEST_MS};
    core_str_t reply = {NULL, 0};
    app_serve_t s;
    while ((s = app_serve(l->app, k.len, k.peer_done, l->wall, &reply)) == APP_NEED_MORE) {
        if (!read_more(l, &k)) {
            return APP_NEED_MORE;
        }
    }
    send_all(l, conn, reply);
    if (s == APP_REFUSE && !k.peer_done) {
        drain(l, conn);
    }
    return s;
}
