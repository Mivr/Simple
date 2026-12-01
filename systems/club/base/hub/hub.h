#ifndef HUB_H
#define HUB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    HUB_MAX_MODULES = 32,
    HUB_MAX_TYPES = 320,
    HUB_MAX_FOLDS = 40,
    HUB_MAX_REACTORS = 40,
    HUB_MAX_READS = 320,
    HUB_MAX_OUTPUTS = 16,
    HUB_MAX_SLICES = HUB_MAX_FOLDS + 1,
    HUB_SLICE_MAX_BYTES = 8388608,
    HUB_SLICE_ALIGN = 64,
    HUB_INDEX_BYTES = 8192,
    HUB_QUEUE_CAP = 1,
    HUB_LOG_CAP = 1,
    HUB_NO_MODULE = 0xFFFF
};

typedef enum {
    HUB_OK = 0,
    HUB_E_ARG,
    HUB_E_ROOT,
    HUB_E_TOO_MANY,
    HUB_E_TYPE_TWICE,
    HUB_E_SLICE_ID,
    HUB_E_SLICE_BYTES,
    HUB_E_SLICE_TWICE,
    HUB_E_NO_SLICE,
    HUB_E_FACT_FROM_FACT,
    HUB_E_WIRING,
    HUB_E_FANOUT,
    HUB_E_MEMORY,
    HUB_E_RUNTIME,
    HUB_E_NOT_READY,
    HUB_E_TYPE,
    HUB_E_KIND,
    HUB_E_SINK,
    HUB_E_FAULT
} hub_rc_t;

typedef struct {
    hub_rc_t rc;
    uint16_t module;
    rxwire_report_t wiring;
} hub_report_t;

typedef struct {
    uint8_t facts;
    uint8_t signals;
    uint8_t flags;
    uint8_t reserved;
} hub_ran_t;

typedef struct {
    void *ctx;
    bool (*facts)(void *ctx, const ev_t *facts, size_t n);
    void (*signal)(void *ctx, const ev_t *signal);
} hub_out_t;

typedef struct {
    rx_t rx_;
    rx_wiring_t wiring_;
    rx_effects_t fx_;
    ev_t facts_[RX_EFFECTS_CAP];
    ev_type_t types_[HUB_MAX_TYPES];
    rx_fold_desc_t folds_[HUB_MAX_SLICES];
    rx_reactor_desc_t reactors_[HUB_MAX_REACTORS];
    rx_slice_t slices_[HUB_MAX_SLICES];
    uint8_t reads_[HUB_MAX_READS];
    uint16_t outputs_[HUB_MAX_OUTPUTS];
    uint8_t dense_[CLUB_SLICE_IDS];
    uint16_t owner_fold_[HUB_MAX_SLICES];
    uint16_t owner_reactor_[HUB_MAX_REACTORS];
    ev_t queue_[HUB_QUEUE_CAP];
    ev_t log_[HUB_LOG_CAP];
    uint64_t index_[HUB_INDEX_BYTES / 8];
    uint64_t outbox_[1];
    bool ready_;
} hub_t;

typedef struct {
    hub_t *hub;
    hub_out_t out;
} hub_sink_t;

typedef struct {
    ev_t *facts;
    size_t facts_cap;
    size_t n_facts;
    ev_t *signals;
    size_t signals_cap;
    size_t n_signals;
    size_t signals_lost;
} hub_memlog_t;

size_t hub_memory_bytes(const club_module_t *const *modules, size_t n);

hub_rc_t hub_open(hub_t *h, const club_module_t *const *modules, size_t n, void *mem, size_t cap,
                  hub_report_t *report);

hub_rc_t hub_run(hub_t *h, const ev_t *input, const hub_out_t *out, hub_ran_t *ran);

hub_rc_t hub_replay(hub_t *h, const ev_t *fact);

const ev_type_t *hub_type(const hub_t *h, uint16_t type);

const void *hub_slice(const hub_t *h, uint8_t slice);

size_t hub_slice_bytes(const hub_t *h, uint8_t slice);

club_slices_t hub_slices(hub_t *h);

club_sink_t hub_sink(hub_sink_t *s);

hub_out_t hub_memlog_out(hub_memlog_t *m);

hub_rc_t hub_memlog_replay(hub_t *h, const hub_memlog_t *m);
#endif
