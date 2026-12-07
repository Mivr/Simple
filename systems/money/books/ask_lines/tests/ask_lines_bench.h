#ifndef SYSTEMS_MONEY_BOOKS_ASK_LINES_TESTS_ASK_LINES_BENCH_H
#define SYSTEMS_MONEY_BOOKS_ASK_LINES_TESTS_ASK_LINES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/ask_lines/ask_lines.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 5,
    BENCH_TAIL_MAX = 65472,
    BENCH_READS = 2,
    BENCH_CAPTURE_BYTES = 20480,
    BENCH_EUR = 978,
    BENCH_BGN = 975,
    BENCH_USD = 840
};

static const int64_t BENCH_TIME_US = 1796112000000000;

typedef struct bench_capture {
    unsigned char bytes[BENCH_CAPTURE_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} bench_capture;

typedef struct bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    uint8_t reads;
    uint8_t reserved[7];
} bench_scene;

typedef struct bench_account_seed {
    const char *label;
    const char *iban;
    uint8_t kind;
    uint8_t reserved;
    uint16_t currency;
    int32_t opened_day;
} bench_account_seed;

bool ask_lines_bench_start(void);
evtest_kit *ask_lines_bench_kit(void);
bankbook_book *ask_lines_bench_book(void);
money_invoices_slice *ask_lines_bench_invoices(void);
bankbook_book *bench_book_aside(void);
money_invoices_slice *bench_invoices_aside(void);
uint8_t ask_lines_bench_account(const bench_account_seed *seed);
uint16_t ask_lines_bench_statement(uint8_t account, const char *from, const char *until);
void ask_lines_bench_files(uint32_t count);
int32_t ask_lines_bench_day(const char *text);

call_request ask_lines_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc ask_lines_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, int64_t time_us);
evtest_rc ask_lines_bench_ask(uint16_t tool, const char *arguments);
uint32_t ask_lines_bench_outputs(void);
bool ask_lines_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes);
bool bench_only(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);

bool ask_lines_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool ask_lines_bench_broken(uint16_t tool, const char *arguments);
bool ask_lines_bench_answered(uint16_t tool, const char *arguments, const books_answered *answered, const char *text);
bool bench_sends_account(const char *arguments, const books_set_account *request);
bool bench_sends_statement(const char *arguments, const books_submit_statement *request);
bool bench_sends_lines(const char *arguments, const books_submit_lines *batch, const books_line_put *lines);
books_line_put ask_lines_bench_line(const char *booked, int64_t amount_cents, uint16_t seq);

void ask_lines_bench_direct(const bench_scene *scene, const call_request *call, int64_t time_us, bench_capture *capture);

#endif
