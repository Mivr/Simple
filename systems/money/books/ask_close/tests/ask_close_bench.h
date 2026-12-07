#ifndef SYSTEMS_MONEY_BOOKS_ASK_CLOSE_TESTS_ASK_CLOSE_BENCH_H
#define SYSTEMS_MONEY_BOOKS_ASK_CLOSE_TESTS_ASK_CLOSE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/ask_close/ask_close.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

enum {
    ASK_BENCH_SYSTEM = 2,
    ASK_BENCH_SLOT = 5,
    ASK_BENCH_TAIL_MAX = 65472,
    ASK_BENCH_BOOK_BYTES = 8192,
    ASK_BENCH_READS = 4,
    ASK_BENCH_FILES = 40,
    ASK_BENCH_SEPTEMBER = 20697,
    ASK_BENCH_OCTOBER = 20727,
    ASK_BENCH_NOVEMBER = 20758,
    ASK_BENCH_DECEMBER = 20788,
    ASK_BENCH_BAR_FROM = 20209,
    ASK_BENCH_GATE_FROM = 20513,
    ASK_BENCH_DEVICES = 3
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
    monthend_months *months;
    bankbook_book *book;
    fiscal_book *fiscal;
    money_invoices_slice *invoices;
} ask_bench_images;

typedef struct ask_bench_record {
    const void *fixed;
    const void *tail;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
} ask_bench_record;

bool ask_close_ask_bench_start(void);
bool ask_close_ask_bench_seeded(void);
ask_bench_images ask_bench_world(void);
void ask_close_ask_bench_account(uint8_t account, const char *label);
void ask_bench_device(const books_fiscal_device_set *device);
books_fiscal_device_set ask_bench_till(uint8_t device, const char *label, const char *serial, uint8_t mirror);
void ask_bench_closed(int32_t month_day);
void ask_bench_files(uint32_t count);

call_request ask_close_ask_bench_call(uint16_t tool, uint32_t args_bytes);
void ask_bench_time(int64_t time_us);
evtest_rc ask_close_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes);
evtest_rc ask_close_ask_bench_ask(uint16_t tool, const char *arguments);
uint32_t ask_close_ask_bench_outputs(void);
bool ask_close_ask_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes);
bool ask_close_ask_bench_only(uint16_t kind, const ask_bench_record *record);
uint16_t ask_bench_answer_kind(uint16_t tool);

bool ask_close_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool ask_close_ask_bench_broken(uint16_t tool, const char *arguments);
bool ask_bench_answers(uint16_t tool, const char *arguments, const books_answered *answered, const char *tail);
bool ask_bench_sends(uint16_t tool, const char *arguments, uint16_t kind, const ask_bench_record *request);

books_monthend_confirm ask_bench_confirm_of(int32_t month_day, uint8_t item, uint8_t action);
books_monthend_set_device ask_bench_change_of(uint8_t device, uint8_t given);
books_monthend_submit_fiscal_report ask_bench_report_of(uint8_t device, uint8_t kind, int32_t month_day);
books_answered ask_bench_read_of(int32_t month_day, uint8_t month_given);

void ask_close_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);
bool ask_close_ask_bench_closed_directly(const ask_bench_book *book, const call_request *call, uint8_t outcome,
                               const char *text);

#endif
