#ifndef SYSTEMS_MONEY_BOOKS_ASK_MATCH_TESTS_ASK_MATCH_BENCH_H
#define SYSTEMS_MONEY_BOOKS_ASK_MATCH_TESTS_ASK_MATCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/ask_match/ask_match.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    ASK_BENCH_SYSTEM = 2,
    ASK_BENCH_SLOT = 5,
    ASK_BENCH_TAIL_MAX = 65472,
    ASK_BENCH_BOOK_BYTES = 8192,
    ASK_BENCH_READS = 6,
    ASK_BENCH_NOVEMBER = 20758,
    ASK_BENCH_NOVEMBER_LAST = 20787,
    ASK_BENCH_OCTOBER = 20727
};

static const int64_t ASK_BENCH_TIME_US = 1796378400000000;

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} ask_bench_book;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    int64_t time_us;
    uint8_t reads;
    uint8_t reserved[7];
} ask_bench_scene;

typedef struct ask_bench_images {
    bankbook_book *book;
    recon_matches *matches;
    money_ledger_shared_ledger *ledger;
    money_invoices_slice *invoices;
    money_bank_bank *bank;
    money_venue_venue *venue;
} ask_bench_images;

bool ask_match_ask_bench_start(void);
evtest_kit *ask_match_ask_bench_kit(void);
ask_bench_images ask_match_ask_bench_world(void);
void ask_bench_account(uint8_t account, const char *label);
void ask_bench_counts(uint32_t lines, uint32_t statements, uint32_t entries, uint32_t invoices);
void ask_bench_requests(uint32_t requests, uint32_t matches);
void ask_bench_person(uint32_t person, const char *email, bool active);
void ask_bench_link(uint32_t invoice, uint32_t request);

call_request ask_match_ask_bench_call(uint16_t tool, uint32_t args_bytes);
void ask_match_ask_bench_time(int64_t time_us);
evtest_rc ask_match_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes);
evtest_rc ask_match_ask_bench_ask(uint16_t tool, const char *arguments);
uint32_t ask_match_ask_bench_outputs(void);
bool ask_match_ask_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes);
typedef struct ask_bench_record {
    const void *fixed;
    const void *tail;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
} ask_bench_record;

bool ask_bench_only(uint16_t kind, const ask_bench_record *record);

bool ask_match_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool ask_match_ask_bench_broken(uint16_t tool, const char *arguments, const char *text);
bool ask_bench_sends_suggest(const char *arguments, const books_suggest *request);
bool ask_bench_sends_apply(const char *arguments, int32_t month_day, uint8_t account);
bool ask_bench_sends_match(const char *arguments, const books_match *request, const books_match_member *members,
                           uint8_t count);
bool ask_bench_sends_unmatch(const char *arguments, uint32_t match, const char *why);
bool ask_bench_sends_void(const char *arguments, uint32_t target, uint8_t what, uint8_t reason);

books_match ask_bench_match_of(uint8_t reason, uint8_t count);
books_match_member ask_bench_member(uint8_t kind, uint32_t ref, int64_t amount_cents);

void ask_match_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);
bool ask_bench_closed_directly(const ask_bench_book *book, const call_request *call, uint8_t outcome,
                               const char *text);

#endif
