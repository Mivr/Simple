#include "lib/base/core/buf.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/route/route.h"

char *app_inbox(app_t *a) {
    return a == NULL ? NULL : a->inbox_;
}

static core_str_t write_reply(app_t *a, const route_reply_t *r) {
    core_buf_t out;
    route_reply_t failed = route_bare(500);
    if (core_buf_init(&out, a->outbox_, sizeof a->outbox_) && route_write(r, &out)) {
        return core_buf_str(&out);
    }
    if (core_buf_init(&out, a->outbox_, sizeof a->outbox_) && route_write(&failed, &out)) {
        return core_buf_str(&out);
    }
    return (core_str_t){NULL, 0};
}

static app_serve_t refuse(app_t *a, route_reply_t r, core_str_t *reply) {
    *reply = write_reply(a, &r);
    return APP_REFUSE;
}

static route_reply_t route_now(app_t *a, int64_t now_utc) {
    route_work_t work = {&a->arena_, a->text_, sizeof a->text_, a->body_, sizeof a->body_};
    route_origins_t origins = {a->origins_, a->n_origins_};
    a->tool_ctx_.now_utc = now_utc;
    return route_request(&a->req_, &origins, &a->server_, &work);
}

static app_serve_t answer(app_t *a, ports_wall_t wall, core_str_t *reply) {
    ports_wall_time_t now = {0, 0};
    route_reply_t r;
    if (wall.ops == NULL || wall.ops->now_utc == NULL || wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) {
        r = route_bare(503);
    } else {
        r = route_now(a, now.sec);
    }
    *reply = write_reply(a, &r);
    return APP_ANSWER;
}

app_serve_t app_serve(app_t *a, size_t len, bool peer_done, ports_wall_t wall, core_str_t *reply) {
    size_t consumed = 0;
    httpsrv_rc_t rc;
    if (reply == NULL) {
        return APP_REFUSE;
    }
    *reply = (core_str_t){NULL, 0};
    if (a == NULL) {
        return APP_REFUSE;
    }
    if (!a->open_ || len > APP_INBOX_CAP) {
        return refuse(a, route_bare(500), reply);
    }
    rc = httpsrv_parse(a->inbox_, len, APP_REQUEST_BODY_MAX, &a->req_, &consumed);
    if (rc == HTTPSRV_DONE) {
        return answer(a, wall, reply);
    }
    if (rc != HTTPSRV_NEED_MORE) {
        return refuse(a, route_parse_error(rc), reply);
    }
    if (len == APP_INBOX_CAP) {
        return refuse(a, route_parse_error(HTTPSRV_BODY_TOO_LARGE), reply);
    }
    return peer_done ? refuse(a, route_parse_error(HTTPSRV_BAD_REQUEST), reply) : APP_NEED_MORE;
}
