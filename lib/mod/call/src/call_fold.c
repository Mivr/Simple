#include <stdint.h>

#include "lib/mod/call/src/call_glue.h"

void call_starts_on_started(call_starts *state, const ev_head *head, const ev_started *event) {
    (void)head;
    state->value = event->starts;
}
