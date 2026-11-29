/* lib/rt/rx/src/rxq.h: private to rx. The input queue pop shared by rx.c and rx_step.c. */
#ifndef RXQ_H
#define RXQ_H

#include "lib/rt/rx/rx.h"

/* Takes the oldest event of the front lane, else of the normal lane. False when the queue is empty. */
bool rxq_pop(rx_t *rx, ev_t *out);

#endif
