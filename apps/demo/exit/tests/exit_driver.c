#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit.h"

exit_driver exit_outlet;

void exit_driver_clear(void) {
    memset(&exit_outlet, 0, sizeof exit_outlet);
}

static void remember(exit_delivery *seen, const evhost_delivery *delivery) {
    desk_answer answer;
    memset(seen, 0, sizeof *seen);
    seen->system = delivery->system;
    seen->kind = delivery->head.kind;
    seen->again = delivery->again;
    seen->opening = exit_outlet.opening;
    seen->process = exit_outlet.process;
    seen->seq = delivery->head.seq;
    seen->time_us = delivery->head.time_us;
    seen->synced_end = evhost_synced_end(&exit_host);
    seen->fsync_delta = simfs_fsyncs(&exit_fs) - exit_tearing.fsyncs_at_append[0];
    if (delivery->head.kind != DESK_ANSWER || delivery->head.len < sizeof answer) return;
    memcpy(&answer, delivery->payload, sizeof answer);
    seen->request = answer.request;
    seen->outcome = answer.outcome;
}

static void push_stand_in(const evhost_delivery *delivery) {
    demo_load_ask ask = exit_ask_of(EXIT_STAND_IN_BASE + exit_outlet.stand_in_count, 1, 0);
    if (exit_outlet.stand_in_count < EXIT_STAND_IN_SLOTS) {
        exit_outlet.stand_in_answer[exit_outlet.stand_in_count] = delivery->head.seq;
    }
    exit_outlet.stand_in_count++;
    if (evhost_synced_end(&exit_host) == 0 || evhost_starts(&exit_host) == 0) exit_outlet.silent_inside++;
    if (exit_push(&ask) != EVHOST_OK) exit_outlet.stand_in_failures++;
}

static void act_as_effect_driver(const evhost_delivery *delivery) {
    if (delivery->system != DEMO_KIOSK || delivery->head.kind != DESK_ANSWER) return;
    if (!delivery->again) {
        if (exit_outlet.effect_count < EXIT_DELIVERIES) exit_outlet.effects[exit_outlet.effect_count++] = delivery->head.seq;
        return;
    }
    exit_outlet.unknowns++;
    if (exit_outlet.stand_ins) push_stand_in(delivery);
}

static bool deliver(void *context, const evhost_delivery *delivery) {
    (void)context;
    if (exit_outlet.before != NULL) exit_outlet.before(delivery);
    if (exit_outlet.dead) return true;
    if (exit_outlet.count < EXIT_DELIVERIES) remember(&exit_outlet.seen[exit_outlet.count], delivery);
    exit_outlet.count++;
    act_as_effect_driver(delivery);
    if (exit_outlet.inside != NULL) exit_outlet.inside(delivery);
    return true;
}

evhost_outlet exit_driver_outlet(void) {
    return (evhost_outlet){.context = NULL, .deliver = deliver};
}

uint32_t exit_deliveries_of(uint16_t system, uint64_t seq, bool *again_seen) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        const exit_delivery *seen = &exit_outlet.seen[index];
        if (seen->system != system || seen->seq != seq) continue;
        found++;
        if (again_seen != NULL && seen->again) *again_seen = true;
    }
    return found;
}
