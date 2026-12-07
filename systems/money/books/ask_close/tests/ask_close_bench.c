#include "systems/money/books/ask_close/tests/ask_close_bench.h"

#include <stddef.h>
#include <string.h>

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 12582912,
    SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16,
    EXPECTED_BYTES = 8192
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_close_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static monthend_state months_live;
static bankbook_state book_live;
static fiscal_state fiscal_live;
static money_invoices_state invoices_live;
static monthend_months months_image;
static bankbook_book book_image;
static fiscal_book fiscal_image;
static money_invoices_slice invoices_image;
static evtest_kit kit;
static bool images_dirty = true;
static int64_t ask_time_us = ASK_BENCH_TIME_US;

static const ev_selector months_selectors[] = {{.name = "books.months", .bytes = sizeof(monthend_months)}};
static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector fiscal_selectors[] = {{.name = "books.fiscal", .bytes = sizeof(fiscal_book)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};

static const ev_module months_standin = {.name = "books.monthend", .selectors = months_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(monthend_state)};
static const ev_module book_standin = {.name = "books.bankbook", .selectors = book_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(bankbook_state)};
static const ev_module fiscal_standin = {.name = "books.fiscal", .selectors = fiscal_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(fiscal_state)};
static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};

static const ev_instance instances[] = {
    {.module = &ask_close_module},
    {.module = &months_standin, .state = &months_live, .state_bytes = sizeof months_live},
    {.module = &book_standin, .state = &book_live, .state_bytes = sizeof book_live},
    {.module = &fiscal_standin, .state = &fiscal_live, .state_bytes = sizeof fiscal_live},
};

static const ev_instance shared[] = {
    {.module = &invoices_standin, .state = &invoices_live, .state_bytes = sizeof invoices_live},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 4};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "books.ask_close", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = ASK_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool ask_close_ask_bench_start(void) {
    static bool opened;
    memset(&months_image, 0, sizeof months_image);
    memset(&book_image, 0, sizeof book_image);
    memset(&fiscal_image, 0, sizeof fiscal_image);
    memset(&invoices_image, 0, sizeof invoices_image);
    images_dirty = true;
    ask_time_us = ASK_BENCH_TIME_US;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

static void seed_devices(void) {
    books_fiscal_device_set bar = ask_bench_till(1, "bar-a", "QB000017", BOOKS_MIRROR_POS);
    books_fiscal_device_set gate = ask_bench_till(2, "gate-b", "QD000029", BOOKS_MIRROR_NONE);
    books_fiscal_device_set old = ask_bench_till(3, "old-c", "QN7", BOOKS_MIRROR_NONE);
    bar.vendor = BOOKS_VENDOR_DAISY;
    bar.pos_register = 3;
    bar.from_day = ASK_BENCH_BAR_FROM;
    memcpy(bar.memory, "77000017", 8);
    bar.memory_len = 8;
    gate.register_kind = BOOKS_REGISTER_DOOR;
    gate.from_day = ASK_BENCH_GATE_FROM;
    memcpy(gate.memory, "06000029", 8);
    gate.memory_len = 8;
    old.to_day = ASK_BENCH_DECEMBER - 1;
    ask_bench_device(&bar);
    ask_bench_device(&gate);
    ask_bench_device(&old);
}

bool ask_close_ask_bench_seeded(void) {
    if (!ask_close_ask_bench_start()) return false;
    seed_devices();
    ask_close_ask_bench_account(1, "till-old");
    ask_close_ask_bench_account(2, "wallet-x");
    ask_close_ask_bench_account(3, "spare-bank");
    ask_bench_files(ASK_BENCH_FILES);
    ask_bench_closed(ASK_BENCH_SEPTEMBER);
    return true;
}

ask_bench_images ask_bench_world(void) {
    ask_bench_images images = {&months_image, &book_image, &fiscal_image, &invoices_image};
    images_dirty = true;
    return images;
}

void ask_close_ask_bench_account(uint8_t account, const char *label) {
    books_bankbook_account_set *held = &book_image.accounts[account - 1u];
    size_t length = strlen(label);
    memset(held, 0, sizeof *held);
    held->account = account;
    held->kind = BOOKS_ACCOUNT_BANK;
    held->label_len = (uint8_t)length;
    memcpy(held->label, label, length);
    if (book_image.n_accounts < account) book_image.n_accounts = account;
    images_dirty = true;
}

books_fiscal_device_set ask_bench_till(uint8_t device, const char *label, const char *serial, uint8_t mirror) {
    books_fiscal_device_set till;
    memset(&till, 0, sizeof till);
    till.device = device;
    till.vendor = BOOKS_VENDOR_DATECS;
    till.register_kind = BOOKS_REGISTER_BAR;
    till.mirror = mirror;
    till.label_len = (uint8_t)strlen(label);
    memcpy(till.label, label, till.label_len);
    till.serial_len = (uint8_t)strlen(serial);
    memcpy(till.serial, serial, till.serial_len);
    till.from_day = ASK_BENCH_GATE_FROM;
    return till;
}

void ask_bench_device(const books_fiscal_device_set *device) {
    fiscal_image.devices[device->device - 1u] = *device;
    if (fiscal_image.n_devices < device->device) fiscal_image.n_devices = device->device;
    images_dirty = true;
}

void ask_bench_closed(int32_t month_day) {
    monthend_month_row *row = &months_image.months[months_image.n_months];
    memset(row, 0, sizeof *row);
    row->month_day = month_day;
    row->state = MONTHEND_STATE_CLOSED;
    row->closes = 1;
    months_image.n_months++;
    images_dirty = true;
}

void ask_bench_files(uint32_t count) {
    invoices_image.n_records = count;
    images_dirty = true;
}

call_request ask_close_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x1112131415161718u, .address = {.system = ASK_BENCH_SYSTEM, .slot = ASK_BENCH_SLOT},
                         .args_bytes = args_bytes};
    return call;
}

void ask_bench_time(int64_t time_us) {
    ask_time_us = time_us;
}

static bool preset_one(const char *selector, const void *image, uint32_t bytes) {
    return evtest_kit_preset(&kit, selector, image, bytes) == EVTEST_OK;
}

static bool preset(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    if (!images_dirty) return true;
    if (!preset_one("books.months", &months_image, sizeof months_image)) return false;
    if (!preset_one("books.book", &book_image, sizeof book_image)) return false;
    if (!preset_one("books.fiscal", &fiscal_image, sizeof fiscal_image)) return false;
    if (!preset_one("money.invoices", &invoices_image, sizeof invoices_image)) return false;
    images_dirty = false;
    return true;
}

evtest_rc ask_close_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = BOOKS_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = ask_time_us};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    if (!preset()) return EVTEST_MEMORY;
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc ask_close_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = ask_close_ask_bench_call(tool, length);
    return ask_close_ask_bench_send(&call, arguments, length);
}

uint32_t ask_close_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool ask_close_ask_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *kind = head.kind;
    *bytes = head.len;
    return true;
}

bool ask_close_ask_bench_only(uint16_t kind, const ask_bench_record *record) {
    evtest_expect want = {.kind = kind, .len = record->fixed_bytes + record->tail_bytes, .payload = expected};
    if (record->fixed_bytes + record->tail_bytes > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, record->fixed, record->fixed_bytes);
    if (record->tail_bytes > 0u) memcpy(expected + record->fixed_bytes, record->tail, record->tail_bytes);
    return evtest_only_output(&kit.bench, &want);
}
