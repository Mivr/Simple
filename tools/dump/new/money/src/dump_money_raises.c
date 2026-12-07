#include <string.h>

#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/invoices/watch/watch.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

enum { SUBJECT_BYTES = 16, NUMBER_BYTES = 4, BYTE_BITS = 8 };

typedef struct number_range {
    uint16_t kind;
    uint32_t first;
    uint32_t last;
} number_range;

typedef struct pending_counts {
    uint32_t pending;
    uint32_t pending_full;
    uint32_t ignored;
} pending_counts;

static void number_subject(uint8_t subject[SUBJECT_BYTES], uint32_t number) {
    memset(subject, 0, SUBJECT_BYTES);
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) subject[index] = (uint8_t)(number >> (BYTE_BITS * index));
}

static void print_pair(dump_new_writer *writer, const char *name, uint16_t kind, uint32_t number) {
    uint8_t subject[SUBJECT_BYTES];
    number_subject(subject, number);
    dump_new_begin(writer, name);
    dump_new_unsigned(writer, "kind", kind);
    dump_new_hex(writer, "subject", subject, SUBJECT_BYTES);
    dump_new_end(writer);
}

static uint32_t print_payreq_range(dump_new_writer *writer, const payreq_raises *raises, number_range range) {
    uint32_t raised = 0;
    for (uint32_t number = range.first; number <= range.last && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        if (!payreq_raised(raises, range.kind, number)) continue;
        print_pair(writer, "payreq.raised", range.kind, number);
        raised++;
    }
    return raised;
}

static void print_counts(dump_new_writer *writer, const char *name, uint32_t raised, pending_counts counts) {
    dump_new_begin(writer, name);
    dump_new_unsigned(writer, "raised", raised);
    dump_new_unsigned(writer, "pending", counts.pending);
    dump_new_unsigned(writer, "pending_full", counts.pending_full);
    dump_new_unsigned(writer, "ignored", counts.ignored);
    dump_new_end(writer);
}

static void print_payreq(dump_new_writer *writer, const payreq_raises *raises) {
    number_range requests = {BANK_NOTIFY_PAYMENT_OVERDUE, 1, PAYREQ_REQUESTS_CAP};
    number_range nights = {BANK_NOTIFY_CARD_GAP, PAYREQ_NIGHT_FIRST, PAYREQ_NIGHT_LAST};
    pending_counts counts = {0, raises->n_pending_full, raises->n_ignored};
    uint32_t raised = print_payreq_range(writer, raises, requests);
    raised += print_payreq_range(writer, raises, nights);
    for (size_t index = 0; index < PAYREQ_PENDING_CAP; index++) {
        if (raises->pending[index].used != 0) counts.pending++;
    }
    print_counts(writer, "payreq.counts", raised, counts);
}

static void print_watch(dump_new_writer *writer, const watch_raises *raises) {
    pending_counts counts = {0, raises->n_pending_full, raises->n_ignored};
    uint32_t raised = 0;
    for (uint32_t invoice = 1; invoice <= WATCH_INVOICES_CAP && dump_new_status(writer) == DUMP_NEW_OK; invoice++) {
        if (!watch_raised(raises, invoice)) continue;
        print_pair(writer, "watch.raised", INVOICES_NOTIFY_UNPAID, invoice);
        raised++;
    }
    for (size_t index = 0; index < WATCH_PENDING_CAP; index++) {
        if (raises->pending[index].used != 0) counts.pending++;
    }
    print_counts(writer, "watch.counts", raised, counts);
}

void dump_money_raises(dump_new_writer *writer) {
    const payreq_raises *payreq = dump_new_state_of(writer, "bank.payreq_raises", sizeof(payreq_raises));
    const watch_raises *watch = dump_new_state_of(writer, "invoices.watch_raises", sizeof(watch_raises));
    if (payreq == NULL || watch == NULL) return;
    print_payreq(writer, payreq);
    print_watch(writer, watch);
}
