#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/signin/fetch/src/signin_fetch_rules.h"

static uint32_t rest_of(uint32_t wait_s, uint32_t age_s) {
    return age_s >= wait_s ? 1u : wait_s - age_s;
}

static bool marked(const signin_pace *pace) {
    return pace->start_fresh != 0u || pace->ok_fresh != 0u || pace->failure_fresh != 0u;
}

static uint32_t wait_of(const signin_pace *pace, const signin_pace_ages *ages) {
    if (marked(pace) || pace->asked != 0u) return 1;
    if (pace->failures == 0u) return pace->fetches == 0u ? 1u : rest_of(SIGNIN_PACE_PERIOD_S, ages->ok_age_s);
    return rest_of(signin_pace_wait_s(pace), ages->start_age_s);
}

clockwake_need fetch_need_aged(const signin_pace *pace, const signin_pace_ages *ages) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    if (pace->in_flight != 0u || !signin_pace_issuer_known(pace)) return need;
    need.seconds = wait_of(pace, ages);
    return need;
}

clockwake_need fetch_need(const signin_pace *pace) {
    signin_pace_ages ages = signin_pace_counted(pace);
    return fetch_need_aged(pace, &ages);
}

clockwake_need fetch_need_at(const signin_pace *pace, int64_t time_us) {
    signin_pace_ages ages = signin_pace_ages_at(pace, time_us);
    return fetch_need_aged(pace, &ages);
}
