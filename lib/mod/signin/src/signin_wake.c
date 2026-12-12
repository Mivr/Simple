#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/signin/src/signin_glue.h"
#include "lib/mod/signin/src/signin_rules.h"

const clockwake_probe signin_clock_probe = {
    .selector = "signin.limiter", .wake_offset = offsetof(signin_limiter, wake_s), .need = signin_need_view};

static uint32_t window_need(const signin_limiter *limiter) {
    if (limiter->lines == 0u || limiter->window_left_s == 0u) return 0;
    if (limiter->fresh != 0u) return 1;
    return limiter->window_left_s < SIGNIN_LIMITER_WINDOW_S ? limiter->window_left_s : SIGNIN_LIMITER_WINDOW_S;
}

static uint32_t age_need(uint32_t age_s, bool age_known) {
    if (!age_known || age_s >= SIGNIN_KEYS_MAX_AGE_S) return 0;
    return SIGNIN_KEYS_MAX_AGE_S - age_s;
}

clockwake_need signin_need(const signin_limiter *limiter, uint32_t age_s, bool age_known) {
    clockwake_need window = {.seconds = window_need(limiter), .data_time = false};
    clockwake_need age = {.seconds = age_need(age_s, age_known), .data_time = false};
    return clockwake_least(window, age);
}

clockwake_need signin_need_view(const ev_view *view, int64_t time_us) {
    const signin_limiter *limiter = signin_read_limiter(view);
    const signin_store *keys = signin_read_keys(view);
    clockwake_need none = {.seconds = 0, .data_time = false};
    (void)time_us;
    if (limiter == NULL || keys == NULL) return none;
    return signin_need(limiter, keys->age_s, keys->age_known == 1u);
}

void signin_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const signin_limiter *held = signin_read_limiter(view);
    const signin_store *keys = signin_read_keys(view);
    signin_limiter limiter;
    bool known;
    uint32_t age_s;
    if (held == NULL || keys == NULL) return;
    limiter = *held;
    signin_limiter_on_tick(&limiter, head, event);
    known = keys->age_known == 1u;
    age_s = known ? signin_age_after(keys->age_s, event->missed) : keys->age_s;
    (void)clockwake_after_tick(out, SIGNIN_SLOT_WAKE, signin_need(&limiter, age_s, known), event);
}

void signin_post_request(const ev_view *view, const caller_check *check, ev_out *out) {
    const signin_limiter *held = signin_read_limiter(view);
    const signin_store *keys = signin_read_keys(view);
    signin_limiter limiter;
    uint32_t shown = 0;
    if (held == NULL || keys == NULL) return;
    limiter = *held;
    if (signin_logged(check)) (void)signin_limiter_take(&limiter, &shown);
    (void)clockwake_after_step(out, SIGNIN_SLOT_WAKE, signin_need(&limiter, keys->age_s, keys->age_known == 1u),
                               held->wake_s);
}
