#ifndef LIB_RT_EVSTEP_SRC_EVSTEP_INTERNAL_H
#define LIB_RT_EVSTEP_SRC_EVSTEP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    EVSTEP_EVENT_PAYLOAD_AT = RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES,
    EVSTEP_RECEIVED_PAYLOAD_AT = RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES,
    EVSTEP_REFUSAL_PAYLOAD_BYTES = EV_STEP_REFUSAL_BYTES - EV_RECORD_EVENT_OVERHEAD,
    EVSTEP_SEQ_HEADROOM = EV_MAX_STEP_BYTES,
    EVSTEP_TRAIL_BLOCK = 1024,
    EVSTEP_GUARD_BYTES = 4096,
    EVSTEP_TABLE_PART = 1 << 30,
    EVSTEP_ZERO_BLOCK = 32,
    EVSTEP_ZERO_PAGE = EVSTEP_PAGE_BYTES,
    EVSTEP_PAGE_PROBES = 4,
    EVSTEP_SIZE_AT = 4,
    EVSTEP_REFERENCE_CRC_AT = EVSTEP_RECEIVED_PAYLOAD_AT
};

typedef struct evstep_work evstep_work;

typedef struct evstep_blob_call {
    evstep_blob_fn blobs;
    void *context;
    const unsigned char *payload;
    uint32_t len;
    uint32_t windows;
    evstep_work *work;
} evstep_blob_call;

typedef struct evstep_turn {
    bool active;
    evplan_instance *instance;
    const ev_handler *handler;
    uint16_t number;
    uint16_t kind;
    uint64_t seq;
    uint32_t scratch_bytes;
    uint32_t first;
    uint32_t committed;
    uint32_t open_at;
    uint16_t open_kind;
    uint16_t open_row;
    bool open;
    uint16_t counts[EV_MAX_EMITS];
} evstep_turn;

typedef struct evstep_trail {
    uint64_t value;
    uint32_t covered;
} evstep_trail;

typedef struct evstep_cache {
    evstep_page *pages;
    uint32_t count;
} evstep_cache;

typedef struct evstep_tally {
    const unsigned char *owned;
    uint32_t owned_bytes;
    bool whole;
    uint64_t kept;
    uint64_t owned_terms;
    uint64_t words;
    uint64_t bytes;
    bool lifted;
    evstep_cache cache;
} evstep_tally;

typedef struct evstep_guard {
    evplan_counts used;
    evstep_trail trail;
    uint32_t base;
    uint32_t payload_len;
    const unsigned char *payload;
    uint64_t steps;
    uint64_t states;
    uint64_t total;
    uint64_t plan;
    uint64_t plan_head;
    uint64_t instance_sum;
    uint32_t clean_to;
    const unsigned char *owned;
    uint32_t owned_bytes;
    bool plan_changed;
    bool unnamed;
    bool total_known;
    bool plan_known;
    bool plan_sums;
    evstep_watching *watching;
} evstep_guard;

typedef struct evstep_fault {
    ev_refusal reason;
    uint16_t instance;
    uint16_t kind;
    uint16_t emit_kind;
    uint64_t at_seq;
} evstep_fault;

struct evstep_work {
    const evstep_engine *engine;
    const evplan *plan;
    evstep_area *area;
    uint16_t system;
    uint16_t input_kind;
    uint64_t input_seq;
    uint32_t start;
    uint32_t end;
    uint64_t limit;
    uint32_t running;
    bool by_reference;
    int64_t time_us;
    uint64_t next_seq;
    uint32_t records;
    evstep_fault fault;
    evstep_turn turn;
    evstep_guard guard;
    ev_out out;
};

bool evstep_engine_holds(const evstep_engine *engine, uint16_t system);
bool evstep_area_holds(const evstep_area *area);
bool evstep_outside(const evstep_area *area, const unsigned char *payload, uint32_t len);
bool evstep_seq_holds(uint64_t seq);
bool evstep_valid(const ev_entry *entry, const unsigned char *payload, uint32_t len, bool stored);

void evstep_begin(evstep_work *work, const evstep_engine *engine, evstep_area *area, uint16_t system);
void evstep_limit(evstep_work *work, uint32_t reservation);
void evstep_result_of(const evstep_work *work, evstep_result *result);

evstep_rc evstep_run_by_reference(const evstep_engine *engine, const evstep_input *input, evstep_area *area,
                                  evstep_result *result);
uint32_t evstep_running_bytes(const evstep_input *input, bool by_reference);
uint32_t evstep_put_input(evstep_work *work, const evstep_input *input);
uint32_t evstep_put_stored(evstep_work *work, const evstep_input *input);
bool evstep_running_holds(const evstep_work *work);
void evstep_compact(evstep_work *work, const evstep_input *input);
void evstep_process(evstep_work *work);
void evstep_handle(evstep_work *work, const evplan_ref *ref, const ev_head *head, const unsigned char *payload);
const evplan_ref *evstep_ref_at(const evplan *plan, uint32_t first, uint32_t index);

void evstep_out_open(evstep_work *work);
uint16_t evstep_relocate(const evplan_instance *instance, uint16_t kind);
uint16_t evstep_emit_row(const evstep_turn *turn, uint16_t kind);

void evstep_close_turn(evstep_work *work);
void evstep_verify_seals(evstep_work *work);

void evstep_refuse(evstep_work *work, ev_refusal reason, uint16_t emit_kind);
void evstep_refuse_unnamed(evstep_work *work, ev_refusal reason);
void evstep_refuse_named(evstep_work *work, ev_refusal reason, uint16_t instance, const ev_head *head);
void evstep_refusal_record(evstep_work *work, const evstep_input *input);
void evstep_zero_step(evstep_work *work);

uint64_t evstep_word_term(uint64_t word, uint64_t position);
uint64_t evstep_word_sum(const unsigned char *bytes, uint32_t count, uint64_t first_word);
uint64_t evstep_word_close(uint64_t sum, uint64_t count);
uint64_t evstep_word_digest(const unsigned char *bytes, uint32_t count);
uint64_t evstep_word_chain(uint64_t digest, uint64_t value);
uint64_t evstep_lifted_term(uint64_t word, uint64_t position);
uint64_t evstep_lifted_sum(const unsigned char *bytes, uint32_t count, uint64_t first_word);
uint64_t evstep_lifted_blocks(const unsigned char *bytes, uint32_t count, uint64_t first_word);
uint64_t evstep_page_seal(uint64_t sum, uint64_t first_word);
evstep_page *evstep_page_slot(const evstep_cache *cache, const unsigned char *bytes, uint64_t first_word);
uint64_t evstep_cached_sum(const evstep_cache *cache, const unsigned char *bytes, uint32_t count, uint64_t first_word);
void evstep_state_tally(evstep_tally *tally, const unsigned char *state, uint32_t bytes);
void evstep_states_tally(const evplan *plan, evstep_tally *tally);
uint64_t evstep_states_digest(const evplan *plan, const unsigned char *owned, uint32_t owned_bytes);
bool evstep_zero(const unsigned char *bytes, uint64_t count);
bool evstep_area_clear(const evstep_area *area);
void evstep_plan_used(const evplan *plan, evplan_counts *counts);
uint64_t evstep_plan_digest(evstep_work *work);
uint64_t evstep_plan_now(evstep_work *work);
uint64_t evstep_view_terms(const evstep_work *work);
void evstep_view_moved(evstep_work *work, uint64_t before);
void evstep_guard_open(evstep_work *work, uint32_t base, const unsigned char *payload, uint32_t payload_len);
void evstep_guard_before(evstep_work *work);
ev_refusal evstep_guard_after(evstep_work *work);
void evstep_guard_fold_before(evstep_work *work, const unsigned char *owned, uint32_t owned_bytes);
typedef struct evstep_target {
    const unsigned char *state;
    uint32_t offset;
    uint32_t bytes;
    uint16_t number;
} evstep_target;

void evstep_guard_fold_watched(evstep_work *work, const evstep_target *target);
ev_refusal evstep_guard_fold_after(evstep_work *work);
uint64_t evstep_states_total(const evstep_work *work);
uint64_t evstep_state_words_before(const evplan *plan, uint16_t system, uint16_t number);
void evstep_watch_open(evstep_work *work);
void evstep_watch_close(const evstep_work *work);
bool evstep_area_unseen_clear(const evstep_watching *watching, const evstep_area *area);
bool evstep_watch_step_holds(const evstep_work *work);
bool evstep_watch_turn_holds(const evstep_work *work);
void evstep_watch_target(evstep_work *work, const evstep_target *target);
void evstep_watch_fold_before(evstep_work *work, const evstep_target *target);
bool evstep_watch_fold_holds(evstep_work *work);
void evstep_check_rest(evstep_work *work);
void evstep_fold_step(evstep_work *work, const ev_head *head, const unsigned char *payload);

const unsigned char *evstep_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes);

#endif
