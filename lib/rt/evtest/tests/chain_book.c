#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/chain.h"

static uint64_t saturated_add(uint64_t total, uint64_t more) {
    return more > UINT64_MAX - total ? UINT64_MAX : total + more;
}

static void log_line(chain_log *log, const ev_head *head, uint32_t from) {
    if (log->count >= CHAIN_LOG_LINES) {
        if (log->dropped < UINT32_MAX) log->dropped++;
        return;
    }
    log->lines[log->count] = (chain_line){.kind = head->kind, .from = (uint16_t)(from & 0xFFFFu), .reserved = 0,
                                          .seq = head->seq, .cause = head->cause};
    log->count++;
}

static void log_go(void *state, const ev_head *head, const unsigned char *payload) {
    chain_go order;
    memcpy(&order, payload, sizeof order);
    log_line(state, head, order.act);
}

static void log_hop(void *state, const ev_head *head, const unsigned char *payload) {
    chain_hop hop;
    memcpy(&hop, payload, sizeof hop);
    log_line(state, head, hop.from);
}

static void tally_hop(void *state, const ev_head *head, const unsigned char *payload) {
    chain_tally *tally = state;
    chain_hop hop;
    memcpy(&hop, payload, sizeof hop);
    (void)head;
    tally->folds = saturated_add(tally->folds, 1);
    tally->weight = saturated_add(tally->weight, hop.depth);
}

static void tally_refused(void *state, const ev_head *head, const unsigned char *payload) {
    chain_tally *tally = state;
    (void)payload;
    tally->refusals = saturated_add(tally->refusals, 1);
    tally->last_cause = head->cause;
}

static const ev_fold log_folds[] = {
    {.kind = CHAIN_GO, .least = sizeof(chain_go), .entry = &chain_go_entry, .fold = log_go},
    {.kind = CHAIN_HOP1, .least = sizeof(chain_hop), .entry = &chain_hop1_entry, .fold = log_hop},
    {.kind = CHAIN_HOP2, .least = sizeof(chain_hop), .entry = &chain_hop2_entry, .fold = log_hop},
    {.kind = CHAIN_HOP3, .least = sizeof(chain_hop), .entry = &chain_hop3_entry, .fold = log_hop},
};

static const ev_fold tally_folds[] = {
    {.kind = CHAIN_HOP1, .least = sizeof(chain_hop), .entry = &chain_hop1_entry, .fold = tally_hop},
    {.kind = CHAIN_HOP2, .least = sizeof(chain_hop), .entry = &chain_hop2_entry, .fold = tally_hop},
    {.kind = CHAIN_HOP3, .least = sizeof(chain_hop), .entry = &chain_hop3_entry, .fold = tally_hop},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = tally_refused},
};

static const ev_selector book_selectors[] = {
    {.name = "chain.log", .offset = 0, .bytes = sizeof(chain_log), .folds = log_folds, .fold_count = 4},
    {.name = "chain.tally", .offset = offsetof(chain_book_state, tally), .bytes = sizeof(chain_tally),
     .folds = tally_folds, .fold_count = 4},
};

const ev_module chain_book_module = {.name = "chain.book", .selectors = book_selectors, .selector_count = 2,
                                     .state_bytes = sizeof(chain_book_state)};
