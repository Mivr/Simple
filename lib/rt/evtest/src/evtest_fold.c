#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evtest/src/evtest_internal.h"

evtest_rc evtest_fold(evtest *bench, const evtest_event *event) {
    static const unsigned char none[EV_ALIGN] = {0};
    evtest_rc checked = evtest_check_event(bench, event);
    ev_head head;
    if (checked != EVTEST_OK) return checked;
    if (!evtest_seq_has_room(bench)) return EVTEST_ARG;
    head = evtest_head_of(event, bench->next_seq);
    evstep_fold(&bench->plan, EVTEST_SYSTEM, &head, event->payload == NULL ? none : event->payload);
    bench->next_seq++;
    return EVTEST_OK;
}
