#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/tests/storm.h"

enum { TURNS_PER_SECOND = 8, TURNS_SPARE = 1000, BETWEEN_TICKS_MS = 500 };

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";

storm_starts storm_log;

uint64_t storm_seconds(void) {
    const fix_book *book = fix_book_of();
    return book == NULL ? UINT64_MAX : book->seconds;
}

static void note_end(const signin_pace *pace) {
    uint32_t age = pace->failures == 0 ? pace->ok_age_s : pace->failure_age_s;
    if (pace->fetches == storm_log.fetches) return;
    storm_log.fetches = pace->fetches;
    if (storm_log.ends < STORM_STARTS) storm_log.ended[storm_log.ends] = storm_seconds() - age;
    storm_log.ends++;
}

void storm_note(void) {
    const signin_pace *pace = fix_pace();
    if (pace != NULL) note_end(pace);
    if (pace == NULL || pace->last_call == storm_log.seen) return;
    storm_log.seen = pace->last_call;
    if (storm_log.count < STORM_STARTS) storm_log.seconds[storm_log.count] = storm_seconds() - pace->start_age_s;
    storm_log.count++;
}

bool storm_serving(void) {
    memset(&storm_log, 0, sizeof storm_log);
    if (fix_start() != HOSTSIM_RUNNING) return false;
    storm_note();
    return true;
}

uint32_t storm_failing(uint16_t status, uint32_t retry_after_s, uint32_t times) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = core_str_from_cstr(KEYS_PATH), .status = status,
                             .outcome = HTTPS_ANSWERED, .exchanged = 1, .retry_after_s = retry_after_s,
                             .times = times};
    return hostsim_rule_add(&fix_sim, &answer);
}

static void call_when_due(const storm_calls *calls, uint64_t elapsed, uint32_t *posted) {
    if (calls == NULL || *posted >= calls->count) return;
    if (elapsed < calls->first_s + calls->every_s * *posted) return;
    (void)fix_call(hostsim_now(&fix_sim) + BETWEEN_TICKS_MS, calls->token);
    *posted += 1u;
}

bool storm_run(uint64_t seconds, const storm_calls *calls) {
    uint64_t from = storm_seconds();
    uint64_t turns = seconds * TURNS_PER_SECOND + TURNS_SPARE;
    uint32_t posted = 0;
    while (storm_seconds() - from < seconds) {
        if (turns == 0 || hostsim_turn(&fix_sim) != HOSTSIM_RUNNING) return false;
        turns--;
        storm_note();
        call_when_due(calls, storm_seconds() - storm_log.seconds[0], &posted);
    }
    return true;
}

bool storm_turn_to_age(uint32_t age_s) {
    uint32_t turns = age_s * TURNS_PER_SECOND + TURNS_SPARE;
    while (fix_pace() != NULL && fix_pace()->start_age_s < age_s) {
        if (turns == 0 || hostsim_turn(&fix_sim) != HOSTSIM_RUNNING) return false;
        turns--;
        storm_note();
    }
    return fix_pace() != NULL && fix_pace()->start_age_s == age_s;
}

uint64_t storm_gap(uint32_t index) {
    if (index == 0 || index >= storm_log.count || index >= STORM_STARTS) return 0;
    return storm_log.seconds[index] - storm_log.seconds[index - 1u];
}
