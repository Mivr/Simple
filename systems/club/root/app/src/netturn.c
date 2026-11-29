#include <string.h>

#include "systems/club/root/app/src/internal.h"

enum { ROOT_TYPE_IDS = 0x100 };

typedef struct {
    club_net_wanted_t wanted;
    club_net_done_t done;
    const club_adapter_t *adapter;
    size_t index;
} net_call_t;

typedef struct {
    app_t *app;
    uint32_t ran;
} net_commands_t;

static club_net_outcome_t outcome_of(app_https_rc_t rc) {
    switch (rc) {
    case APP_HTTPS_UNREACHABLE:
    case APP_HTTPS_TLS:
        return CLUB_NET_UNREACHABLE;
    case APP_HTTPS_TIMEOUT:
        return CLUB_NET_TIMEOUT;
    case APP_HTTPS_TOO_LARGE:
        return CLUB_NET_TOO_LARGE;
    case APP_HTTPS_REFUSED:
        return CLUB_NET_REFUSED;
    case APP_HTTPS_OK:
    case APP_HTTPS_BAD_ANSWER:
        return CLUB_NET_BAD_ANSWER;
    }
    return CLUB_NET_BAD_ANSWER;
}

static uint32_t budget_ms(uint32_t asked) {
    if (asked == 0) {
        return APP_NET_DEADLINE_DEFAULT_MS;
    }
    return asked > APP_NET_DEADLINE_MAX_MS ? APP_NET_DEADLINE_MAX_MS : asked;
}

static int64_t wall_now(ports_wall_t wall) {
    ports_wall_time_t now = {0, 0};
    if (wall.ops == NULL || wall.ops->now_utc == NULL || wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) {
        return 0;
    }
    return now.sec;
}

static bool run_command(void *ctx, const ev_t *command) {
    net_commands_t *c = ctx;
    bool root = command != NULL && command->h.type >= CLUB_BASE_ROOT && command->h.type < CLUB_BASE_ROOT + ROOT_TYPE_IDS;
    hub_out_t out = app_plain_out(c->app);
    hub_rc_t rc;
    if (command == NULL || root || c->app->dead_) {
        return false;
    }
    rc = hub_run(&c->app->hub_, command, &out, NULL);
    app_count_run(c->app, rc);
    if (c->app->dead_ || (rc != HUB_OK && rc != HUB_E_FAULT)) {
        return false;
    }
    c->ran++;
    return true;
}

static void push_done(app_t *a, const club_net_done_t *done) {
    ev_t e;
    if (ev_put(&e, hub_type(&a->hub_, CLUB_NET_DONE), done, sizeof *done)) {
        (void)app_run_plain(a, &e);
    }
}

static club_net_done_t done_for(const club_net_wanted_t *wanted, club_net_outcome_t outcome) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = wanted->call;
    done.op = wanted->op;
    done.adapter = wanted->adapter;
    done.outcome = (uint8_t)outcome;
    return done;
}

static void answer_refusals(app_t *a, ports_wall_t wall) {
    size_t n = a->n_refusals_;
    for (size_t i = 0; i < n && !a->dead_ && a->n_refusals_ > 0; i++) {
        club_net_done_t done = done_for(&a->refusals_[0], CLUB_NET_LIMITED);
        a->n_refusals_--;
        memmove(a->refusals_, a->refusals_ + 1, a->n_refusals_ * sizeof a->refusals_[0]);
        done.now_utc = wall_now(wall);
        push_done(a, &done);
    }
}

static uint16_t retry_after_of(uint32_t seconds) {
    return seconds > UINT16_MAX ? (uint16_t)UINT16_MAX : (uint16_t)seconds;
}

static void parse_answer(app_t *a, net_call_t *c, const app_https_answer_t *answer) {
    size_t mark = core_arena_mark(&a->arena_);
    net_commands_t ran = {a, 0};
    club_commands_t out = {&ran, run_command};
    core_str_t body = {a->net_body_, answer->body_len};
    club_net_outcome_t outcome = c->adapter->parse(app_session(a, c->index), &c->wanted, answer->status, body,
                                                   &a->arena_, &out, c->done.arg);
    size_t used = core_arena_used(&a->arena_);
    memset(a->arena_mem_ + mark, 0, used - mark);
    (void)core_arena_reset_to(&a->arena_, mark);
    memset(a->net_body_, 0, answer->body_len);
    c->done.outcome = (uint8_t)outcome;
    c->done.http_status = answer->status;
    c->done.retry_after_s = retry_after_of(answer->retry_after_s);
    c->done.commands = ran.ran;
}

static app_https_rc_t exchange(app_t *a, const club_request_t *request, uint64_t deadline,
                               app_https_answer_t *answer) {
    app_https_rc_t rc = APP_HTTPS_UNREACHABLE;
    if (a->https_.exchange != NULL) {
        rc = a->https_.exchange(a->https_.ctx, request, deadline, a->net_body_, sizeof a->net_body_, answer);
    }
    if (rc == APP_HTTPS_OK && answer->body_len > sizeof a->net_body_) {
        rc = APP_HTTPS_BAD_ANSWER;
    }
    return rc;
}

static bool build(app_t *a, net_call_t *c, club_request_t *request) {
    club_slices_t slices = hub_slices(&a->hub_);
    club_config_t config = app_config(a);
    core_buf_t scratch;
    memset(request, 0, sizeof *request);
    return core_buf_init(&scratch, a->net_request_, sizeof a->net_request_) &&
           c->adapter->build(app_session(a, c->index), &config, &slices, &c->wanted, &scratch, request) &&
           request->host.ptr != NULL && request->host.len > 0;
}

static void run_call(app_t *a, net_call_t *c, ports_clock_t mono) {
    uint64_t deadline = mono.ops->now_ms(mono.ctx) + budget_ms(c->wanted.deadline_ms);
    club_request_t request;
    app_https_answer_t answer = {0, 0, 0};
    app_https_rc_t rc;
    bool built = build(a, c, &request);
    rc = built ? exchange(a, &request, deadline, &answer) : APP_HTTPS_REFUSED;
    memset(a->net_request_, 0, sizeof a->net_request_);
    memset(&request, 0, sizeof request);
    if (rc == APP_HTTPS_OK) {
        parse_answer(a, c, &answer);
        return;
    }
    c->done.outcome = (uint8_t)outcome_of(rc);
}

static void take_oldest(app_t *a, net_call_t *c) {
    c->wanted = a->net_queue_[0];
    a->n_net_--;
    memmove(a->net_queue_, a->net_queue_ + 1, a->n_net_ * sizeof a->net_queue_[0]);
    c->done = done_for(&c->wanted, CLUB_NET_OK);
    c->index = 0;
    c->adapter = app_adapter_by_id(c->wanted.adapter, &c->index);
}

static void exchange_oldest(app_t *a, ports_clock_t mono, ports_wall_t wall) {
    net_call_t c;
    take_oldest(a, &c);
    if (c.adapter == NULL) {
        c.done.outcome = CLUB_NET_LIMITED;
    } else {
        a->net_busy_ = true;
        a->net_busy_adapter_ = c.wanted.adapter;
        run_call(a, &c, mono);
        a->net_busy_ = false;
        if (app_is_access(c.adapter)) {
            app_access_log_keys(a, &c.done);
        }
    }
    c.done.now_utc = wall_now(wall);
    if (!a->dead_) {
        push_done(a, &c.done);
    }
}

app_rc_t app_net_turn(app_t *a, ports_clock_t mono, ports_wall_t wall) {
    if (a == NULL || !a->open_ || mono.ops == NULL || mono.ops->now_ms == NULL) {
        return APP_E_ARG;
    }
    if (!a->dead_) {
        answer_refusals(a, wall);
    }
    if (!a->dead_ && a->n_net_ > 0) {
        exchange_oldest(a, mono, wall);
    }
    return a->dead_ ? APP_E_LOG : APP_OK;
}

void app_use_https(app_t *a, app_https_t https) {
    if (a != NULL) {
        a->https_ = https;
    }
}
