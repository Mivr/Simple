#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_glue.h"

void icash_parse_receipts_tills_from(const icash_tills_set *event, icash_parse_receipts_tills *tills) {
    memset(tills, 0, sizeof *tills);
    memcpy(tills->door, event->door, sizeof tills->door);
    memcpy(tills->bar, event->bar, sizeof tills->bar);
    memcpy(tills->cash, event->cash, sizeof tills->cash);
    memcpy(tills->card, event->card, sizeof tills->card);
    for (size_t tip = 0; tip < ICASH_TILLS_TIPS; tip++) {
        memcpy(tills->tip[tip], &event->tip[tip * ICASH_TILLS_TIP_BYTES], sizeof tills->tip[tip]);
    }
    memcpy(tills->tip_bytes, event->tip_bytes, sizeof tills->tip_bytes);
    tills->door_count = event->door_count;
    tills->bar_count = event->bar_count;
    tills->cash_count = event->cash_count;
    tills->card_count = event->card_count;
    tills->tip_count = event->tip_count;
}

void icash_parse_receipts_tills_on_tills_set(icash_parse_receipts_tills *state, const ev_head *head,
                                              const icash_tills_set *event) {
    (void)head;
    icash_parse_receipts_tills_from(event, state);
}
