#include "systems/club/base/hub/hub.h"

size_t hub_memory_bytes(const club_module_t *const *modules, size_t n) {
    (void)modules;
    (void)n;
    return 0;
}

hub_rc_t hub_open(hub_t *h, const club_module_t *const *modules, size_t n, void *mem, size_t cap,
                  hub_report_t *report) {
    (void)h;
    (void)modules;
    (void)n;
    (void)mem;
    (void)cap;
    if (report != NULL) {
        report->rc = HUB_E_ARG;
        report->module = HUB_NO_MODULE;
    }
    return HUB_E_ARG;
}

hub_rc_t hub_run(hub_t *h, const ev_t *input, const hub_out_t *out, hub_ran_t *ran) {
    (void)h;
    (void)input;
    (void)out;
    (void)ran;
    return HUB_E_NOT_READY;
}

hub_rc_t hub_replay(hub_t *h, const ev_t *fact) {
    (void)h;
    (void)fact;
    return HUB_E_NOT_READY;
}

const ev_type_t *hub_type(const hub_t *h, uint16_t type) {
    (void)h;
    (void)type;
    return NULL;
}

const void *hub_slice(const hub_t *h, uint8_t slice) {
    (void)h;
    (void)slice;
    return NULL;
}

size_t hub_slice_bytes(const hub_t *h, uint8_t slice) {
    (void)h;
    (void)slice;
    return 0;
}

static const void *no_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    (void)slice;
    return NULL;
}

club_slices_t hub_slices(hub_t *h) {
    return (club_slices_t){h, no_slice};
}

static club_submit_rc_t no_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    (void)ctx;
    (void)command;
    (void)facts;
    (void)cap;
    if (n_facts != NULL) {
        *n_facts = 0;
    }
    return CLUB_SUBMIT_FAILED;
}

club_sink_t hub_sink(hub_sink_t *s) {
    return (club_sink_t){s, no_submit};
}

static bool no_facts(void *ctx, const ev_t *facts, size_t n) {
    (void)ctx;
    (void)facts;
    (void)n;
    return false;
}

static void no_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

hub_out_t hub_memlog_out(hub_memlog_t *m) {
    return (hub_out_t){m, no_facts, no_signal};
}

hub_rc_t hub_memlog_replay(hub_t *h, const hub_memlog_t *m) {
    (void)h;
    (void)m;
    return HUB_E_NOT_READY;
}
