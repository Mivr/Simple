#include "systems/club/root/app/src/internal.h"

bool app_run_plain(app_t *a, const ev_t *input) {
    hub_out_t out = app_plain_out(a);
    if (a->dead_) {
        return false;
    }
    app_count_run(a, hub_run(&a->hub_, input, &out, NULL));
    return !a->dead_;
}

app_rc_t app_tick(app_t *a, int64_t now_utc, uint64_t mono_ms) {
    club_tick_t tick = {now_utc, mono_ms};
    ev_t e;
    if (a == NULL || !a->open_ || a->in_call_) {
        return APP_E_ARG;
    }
    if (a->dead_) {
        return APP_E_LOG;
    }
    app_access_start(a, now_utc);
    if (!ev_put(&e, hub_type(&a->hub_, CLUB_TICK), &tick, sizeof tick)) {
        return APP_E_RUNTIME;
    }
    e.h.mono_ms = mono_ms;
    return app_run_plain(a, &e) ? APP_OK : APP_E_LOG;
}

bool app_wrote(const app_t *a) {
    return a != NULL && a->open_ && !a->dead_ && a->wrote_;
}
