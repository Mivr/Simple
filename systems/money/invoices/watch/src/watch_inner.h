#ifndef SYSTEMS_MONEY_INVOICES_WATCH_SRC_WATCH_INNER_H
#define SYSTEMS_MONEY_INVOICES_WATCH_SRC_WATCH_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/watch/src/watch_glue.h"

enum { WATCH_MICROSECONDS = 1000000, WATCH_WORD_BITS = 64 };

typedef struct watch_scene {
    const watch_raises *raises;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const money_ledger_shared_ledger *ledger;
    int32_t today;
} watch_scene;

bool watch_invoice_valid(uint32_t invoice);
void watch_subject_put(uint8_t subject[INVOICES_SUBJECT_BYTES], uint32_t invoice);
bool watch_subject_get(const uint8_t subject[INVOICES_SUBJECT_BYTES], uint32_t *invoice);
bool watch_now_s(const ev_head *head, int64_t *now_s);

bool watch_free(const watch_raises *raises, uint32_t invoice);
bool watch_pending_room(const watch_raises *raises);
const watch_pending *watch_pending_by_seq(const watch_raises *raises, uint64_t seq);

bool watch_unpaid(const watch_scene *scene, uint32_t invoice);
void watch_raise_unpaid(ev_out *out, const money_invoices_slice *invoices, uint32_t invoice);

#endif
