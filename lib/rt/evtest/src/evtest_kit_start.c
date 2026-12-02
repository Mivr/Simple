#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

evtest_rc evtest_kit_start(evtest_kit *kit, uint64_t starts, int64_t time_us) {
    _Alignas(EV_ALIGN) ev_started started = {.starts = starts};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started, .time_us = time_us,
                          .stored = false};
    evtest_rc checked;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    if (starts == 0) return EVTEST_ARG;
    checked = evtest_check_event(&kit->bench, &event);
    if (checked == EVTEST_OK) checked = evtest_kit_step_ready(kit, &event);
    if (checked != EVTEST_OK) return checked;
    if (!evtest_journal_refold(kit)) return EVTEST_ARG;
    return evtest_kit_step_run(kit, &event);
}
