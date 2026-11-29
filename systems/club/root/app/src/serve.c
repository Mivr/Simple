#include "lib/base/core/buf.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/src/internal.h"
#include "systems/club/root/route/route.h"

enum { STATUS_FORBIDDEN = 403, STATUS_FAILED = 500, STATUS_UNSYNCED = 503 };

char *app_inbox(app_t *a) {
    return a == NULL ? NULL : a->inbox_;
}

static core_str_t write_reply(app_t *a, const route_reply_t *r) {
    core_buf_t out;
    route_reply_t failed = route_bare(STATUS_FAILED);
    if (core_buf_init(&out, a->outbox_, sizeof a->outbox_) && route_write(r, &out)) {
        return core_buf_str(&out);
    }
    if (core_buf_init(&out, a->outbox_, sizeof a->outbox_) && route_write(&failed, &out)) {
        return core_buf_str(&out);
    }
    return (core_str_t){NULL, 0};
}

static app_serve_t refuse(app_t *a, httpsrv_rc_t rc, core_str_t *reply) {
    route_reply_t r = route_parse_error(rc);
    *reply = write_reply(a, &r);
    return APP_REFUSE;
}

static app_serve_t failed(app_t *a, core_str_t *reply) {
    route_reply_t r = route_bare(STATUS_FAILED);
    *reply = write_reply(a, &r);
    return a->open_ && a->dead_ ? APP_STOP : APP_REFUSE;
}

static bool route_now(app_t *a, int64_t now_utc, route_reply_t *r) {
    route_work_t work = {&a->arena_, a->text_, sizeof a->text_, a->body_, sizeof a->body_};
    route_origins_t origins = {a->origins_, a->n_origins_};
    a->now_utc_ = now_utc;
    a->wrote_ = false;
    if (!app_check_caller(a)) {
        *r = route_bare(STATUS_FORBIDDEN);
        return app_end_call(a);
    }
    *r = route_request(&a->req_, &origins, &a->server_, &work);
    return app_end_call(a);
}

static app_serve_t answer(app_t *a, ports_wall_t wall, core_str_t *reply) {
    ports_wall_time_t now = {0, 0};
    route_reply_t r = route_bare(STATUS_UNSYNCED);
    if (wall.ops != NULL && wall.ops->now_utc != NULL && wall.ops->now_utc(wall.ctx, &now) == PORTS_WALL_OK &&
        !route_now(a, now.sec, &r)) {
        return failed(a, reply);
    }
    *reply = write_reply(a, &r);
    return APP_ANSWER;
}

static app_serve_t parse(app_t *a, size_t len, bool peer_done, ports_wall_t wall, core_str_t *reply) {
    size_t consumed = 0;
    httpsrv_rc_t rc = httpsrv_parse(a->inbox_, len, APP_REQUEST_BODY_MAX, &a->req_, &consumed);
    if (rc == HTTPSRV_DONE) {
        return answer(a, wall, reply);
    }
    if (rc != HTTPSRV_NEED_MORE) {
        return refuse(a, rc, reply);
    }
    if (len == APP_INBOX_CAP) {
        return refuse(a, HTTPSRV_BODY_TOO_LARGE, reply);
    }
    return peer_done ? refuse(a, HTTPSRV_BAD_REQUEST, reply) : APP_NEED_MORE;
}

app_serve_t app_serve(app_t *a, size_t len, bool peer_done, ports_wall_t wall, core_str_t *reply) {
    if (reply == NULL) {
        return APP_REFUSE;
    }
    *reply = (core_str_t){NULL, 0};
    if (a == NULL) {
        return APP_REFUSE;
    }
    a->wrote_ = false;
    if (!a->open_ || a->dead_ || len > APP_INBOX_CAP) {
        return failed(a, reply);
    }
    return parse(a, len, peer_done, wall, reply);
}
