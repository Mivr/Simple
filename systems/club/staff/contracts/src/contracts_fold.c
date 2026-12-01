#include "systems/club/staff/contracts/contracts.h"

void contracts_fold(void *slice, const ev_t *event) {
    (void)slice;
    (void)event;
}

void contracts_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}

void contracts_watch(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}
