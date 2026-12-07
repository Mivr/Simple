#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_ASK_TESTS_INVOICES_ASK_BENCH_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_ASK_TESTS_INVOICES_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/invoices/invoices_ask/invoices_ask.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    ASK_BENCH_SYSTEM = 2,
    ASK_BENCH_SLOT = 4,
    ASK_BENCH_TAIL_MAX = 65472,
    ASK_BENCH_BOOK_BYTES = 8192,
    ASK_BENCH_READS = 2,
    ASK_BENCH_PARTS = 4
};

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} ask_bench_book;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    uint8_t reads;
} ask_bench_scene;

typedef struct ask_bench_record {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const char *parts[ASK_BENCH_PARTS];
} ask_bench_record;

bool ask_bench_start(void);
evtest_kit *invoices_ask_bench_kit(void);
money_invoices_slice *ask_bench_invoices(void);
money_ledger_shared_ledger *ask_bench_ledger(void);
void ask_bench_invoices_held(uint32_t count);
void ask_bench_entries_held(uint32_t count);
void ask_bench_checksum_of(uint32_t invoice, uint8_t checksum[INVOICES_CHECKSUM_BYTES]);
const char *invoices_ask_bench_repeat(const char *piece, uint32_t times);

call_request invoices_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc invoices_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc invoices_ask_bench_ask(uint16_t tool, const char *arguments);
uint32_t invoices_ask_bench_outputs(void);
bool ask_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes);
bool invoices_ask_bench_only(const ask_bench_record *record);
bool ask_bench_record_is(uint16_t tool, const char *arguments, const ask_bench_record *record);

bool invoices_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool invoices_ask_bench_broken(uint16_t tool, const char *arguments);
bool ask_bench_files_read(const char *arguments, uint8_t include_unreadable, uint32_t offset);
bool ask_bench_list_read(uint16_t tool, const char *arguments, const invoices_answered_list *answered,
                         const char *supplier);
bool ask_bench_sends_file(const char *arguments, const invoices_submit_file *request, const char *path,
                          const char *drive_id);
bool ask_bench_sends_reading(const char *arguments, const invoices_submit_reading *request,
                             const char *const texts[ASK_BENCH_PARTS]);
bool ask_bench_sends_correct(const char *arguments, const invoices_correct *request, const char *const texts[3]);
bool ask_bench_sends_link(const char *arguments, const invoices_link_payment *request, const char *note);
bool ask_bench_sends_unlink(const char *arguments, uint32_t invoice);
bool ask_bench_sends_mark(const char *arguments, uint32_t invoice, const char *reason);

void invoices_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);

#endif
