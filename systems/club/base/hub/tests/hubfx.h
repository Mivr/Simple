#ifndef HUB_TESTS_HUBFX_H
#define HUB_TESTS_HUBFX_H

#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"

enum {
    HFX_TALLY_ADD = 0x0B00,
    HFX_TALLY_ADDED = 0x0B40,
    HFX_TALLY_MILESTONE = 0x0B41,
    HFX_TALLY_REJECTED = 0x0B42,
    HFX_LEDGER_NOTE = 0x0C00,
    HFX_LEDGER_NOTED = 0x0C40,
    HFX_LEDGER_PING = 0x0C80,
    HFX_LEDGER_ECHO = 0x0C81,
    HFX_CLOCK_MINUTE = 0x0D40,
    HFX_GREEDY_GO = 0x0E00,
    HFX_GREEDY_DONE = 0x0E40,
    HFX_UNKNOWN = 0x0E7F
};

enum { HFX_SLICE_LEDGER = 4, HFX_SLICE_CLOCK = 8, HFX_SLICE_GREEDY = 12, HFX_SLICE_TALLY = 24 };

enum { HFX_TALLY_CAP = 1000, HFX_GREEDY_MAX_EMIT = 2 };

enum { HGEN_MODULES = HUB_MAX_MODULES + 1, HGEN_LIST = 255, HGEN_FOLD_BYTES = 64, HGEN_FIRST_ID = 0x1000 };

enum { HFX_REC_CAP = 32 };

typedef struct {
    uint32_t a;
    uint32_t b;
} hfx_pair_t;

typedef struct {
    uint16_t types[HFX_REC_CAP];
    bool fact[HFX_REC_CAP];
    hfx_pair_t pairs[HFX_REC_CAP];
    size_t n;
    unsigned fact_calls;
    unsigned signal_calls;
    bool refuse;
    ev_t last_signal;
} hfx_rec_t;

typedef struct {
    uint32_t total;
    uint32_t n_added;
    uint32_t n_rejected;
    uint32_t hundreds;
} hfx_tally_t;

typedef struct {
    uint32_t n_notes;
    uint32_t last_tag;
    uint32_t last_total;
    uint32_t reserved;
} hfx_ledger_t;

typedef struct {
    uint32_t minute;
    uint32_t n_minutes;
} hfx_clock_t;

typedef struct {
    uint32_t n_done;
    uint32_t reserved;
} hfx_greedy_t;

extern const club_module_t hfx_ledger_module;
extern const club_module_t hfx_tally_module;
extern const club_module_t hfx_clock_module;
extern const club_module_t hfx_greedy_module;

ev_t hfx_ev(uint16_t type, uint32_t a, uint32_t b);
ev_t hfx_tick(int64_t now_utc);
hfx_pair_t hfx_pair(const ev_t *e);
hub_out_t hfx_rec_out(hfx_rec_t *r);

void hgen_reset(void);
club_module_t *hgen_module(size_t i);
const club_module_t *const *hgen_modules(void);
ev_type_t *hgen_types(club_module_t *m, size_t n, uint16_t first_id, uint8_t cls);
club_fold_t *hgen_folds(club_module_t *m, size_t n, uint8_t first_slice);
club_reactor_t *hgen_reactors(club_module_t *m, size_t n);
const uint16_t *hgen_same_ids(uint16_t id);
const uint16_t *hgen_run_of_ids(uint16_t first);
const uint8_t *hgen_same_slices(uint8_t slice);
void *hgen_memory(void);
size_t hgen_memory_cap(void);
hub_rc_t hgen_open(hub_t *h, size_t n, hub_report_t *report);
#endif
