#include "systems/money/books/view_devices/tests/view_devices_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 8388608, STEP_BYTES = 65536, SENT_BYTES = 8192, MICROSECONDS = 1000000,
       EVENING_S = 36000, FOLD_BYTES = 512, TEXT_JOINED = 8192 };

const char devices_not_available[] = "the month-end tools are not available.\n";

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static fiscal_state fiscal_live;
static monthend_state months_live;
static money_sales_shared_state sales_live;
static fiscal_state fiscal_standin_state;
static monthend_state months_standin_state;
static evtest_kit kit;
static bool opened;
static uint32_t receipts;

static const ev_selector fiscal_selectors[] = {{.name = "books.fiscal", .bytes = sizeof(fiscal_book)}};
static const ev_selector months_selectors[] = {{.name = "books.months", .bytes = sizeof(monthend_months)}};
static const ev_selector sales_selectors[] = {{.name = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)}};

static const ev_module fiscal_standin = {.name = "books.fiscal", .selectors = fiscal_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(fiscal_state)};
static const ev_module months_standin = {.name = "books.monthend", .selectors = months_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(monthend_state)};
static const ev_module sales_standin = {.name = "money.sales_shared", .selectors = sales_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_sales_shared_state)};

static const ev_instance instances[] = {
    {.module = &view_devices_module},
    {.module = &fiscal_standin, .state = &fiscal_standin_state, .state_bytes = sizeof fiscal_standin_state},
    {.module = &months_standin, .state = &months_standin_state, .state_bytes = sizeof months_standin_state},
};

static const ev_instance shared[] = {
    {.module = &sales_standin, .state = &sales_live, .state_bytes = sizeof sales_live},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 3};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "books.view_devices", .area = area, .area_bytes = sizeof area,
                            .system_number = DEVICES_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool devices_open(void) {
    memset(&fiscal_live, 0, sizeof fiscal_live);
    memset(&months_live, 0, sizeof months_live);
    memset(&sales_live, 0, sizeof sales_live);
    receipts = 0;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *devices_kit(void) {
    return &kit;
}

fiscal_book *devices_book(void) {
    return &fiscal_live.book;
}

monthend_months *devices_months(void) {
    return &months_live.months;
}

money_sales_shared_sales *devices_sales(void) {
    return &sales_live.sales;
}

int32_t devices_day(const char *text) {
    int32_t day = 0;
    if (text == NULL || !eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

typedef struct fold_target {
    const ev_selector *selector;
    void *state;
} fold_target;

static bool fold_into(const fold_target *target, uint16_t kind, const void *payload, size_t size) {
    const ev_selector *selector = target->selector;
    static _Alignas(8) unsigned char bytes[FOLD_BYTES];
    ev_head head = {.len = (uint32_t)size, .kind = kind, .seq = 1, .time_us = (int64_t)1796112000 * MICROSECONDS};
    memset(bytes, 0, sizeof bytes);
    memcpy(bytes, payload, size);
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != kind) continue;
        selector->folds[index].fold(target->state, &head, bytes);
        return true;
    }
    return false;
}

static void put_text(char *field, uint8_t *length, const char *text, size_t most) {
    size_t count = text == NULL ? 0 : strlen(text);
    if (count > most) count = most;
    if (count > 0) memcpy(field, text, count);
    *length = (uint8_t)count;
}

uint8_t devices_device(const devices_device_seed *seed) {
    books_fiscal_device_set device;
    memset(&device, 0, sizeof device);
    device.device = (uint8_t)(fiscal_live.book.n_devices + 1u);
    device.register_kind = seed->register_kind;
    device.mirror = seed->mirror;
    device.vendor = seed->vendor;
    device.pos_register = seed->pos_register;
    device.from_day = devices_day(seed->from);
    device.to_day = devices_day(seed->until);
    put_text(device.label, &device.label_len, seed->label, BOOKS_DEVICE_LABEL_MAX);
    put_text(device.serial, &device.serial_len, seed->serial, BOOKS_SERIAL_MAX);
    put_text(device.memory, &device.memory_len, seed->memory, BOOKS_MEMORY_MAX);
    if (!fold_into(&(fold_target){&fiscal_module.selectors[0], &fiscal_live}, BOOKS_FISCAL_DEVICE_SET, &device, sizeof device)) return 0;
    return device.device;
}

bool devices_report(const devices_report_seed *seed) {
    books_fiscal_report_set report;
    uint32_t before = fiscal_live.book.n_reports;
    memset(&report, 0, sizeof report);
    report.device = seed->device;
    report.kind = seed->kind;
    report.source = seed->source == 0u ? BOOKS_REPORT_PRINTED : seed->source;
    report.currency = seed->currency == 0u ? 978u : seed->currency;
    report.month_day = devices_day(seed->month);
    report.flags = seed->flags;
    report.review = seed->review;
    report.file = seed->file;
    report.first_z = seed->first_z;
    report.last_z = seed->last_z;
    report.z_count = seed->z_count;
    memcpy(report.amounts, seed->amounts, sizeof report.amounts);
    memcpy(report.rates, seed->rates, sizeof report.rates);
    return fold_into(&(fold_target){&fiscal_module.selectors[0], &fiscal_live}, BOOKS_FISCAL_REPORT_SET, &report, sizeof report) &&
           fiscal_live.book.n_reports == before + 1u;
}

bool devices_receipt(const devices_sale *given) {
    money_sales_receipt sale;
    memset(&sale, 0, sizeof sale);
    sale.receipt = ++receipts;
    sale.night = devices_day(given->night);
    sale.complete_utc = eutime_night_start_utc(sale.night, 7200) + EVENING_S;
    sale.cash_cents = given->cash;
    sale.card_cents = given->card;
    sale.tip_cents = given->tip;
    sale.reg = given->register_kind;
    sale.status = MONEY_RECEIPT_COMPLETE;
    sale.kind = given->refund ? MONEY_RECEIPT_REFUND : MONEY_RECEIPT_SALE;
    return fold_into(&(fold_target){&money_sales_shared_module.selectors[0], &sales_live.sales}, MONEY_SALES_RECEIPT_SET, &sale,
                     sizeof sale);
}

bool devices_waive(const char *month, uint8_t subject, uint8_t report) {
    books_monthend_marked mark;
    memset(&mark, 0, sizeof mark);
    mark.month_day = devices_day(month);
    mark.item = BOOKS_ITEM_FISCAL;
    mark.action = BOOKS_MARK_WAIVE;
    mark.subject = subject;
    mark.report = report;
    mark.person = 1;
    memcpy(mark.note, "checked by hand", 15);
    return fold_into(&(fold_target){&monthend_module.selectors[0], &months_live}, BOOKS_MONTHEND_MARKED, &mark, sizeof mark);
}

books_answered devices_answered(uint16_t tool, uint8_t outcome) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = (call_request){.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                              .caller = CALL_CALLER_PERSON},
                                   .starts = 0x1112131415161718u, .address = {.system = DEVICES_SYSTEM, .slot = DEVICES_SLOT}};
    answered.outcome = outcome;
    return answered;
}

books_answered devices_read(uint16_t tool, const char *month, bool given) {
    books_answered answered = devices_answered(tool, BOOKS_OUTCOME_READ);
    answered.month_day = devices_day(month);
    answered.month_given = given ? 1u : 0u;
    return answered;
}

static evtest_rc publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "books.fiscal", &fiscal_live.book, sizeof fiscal_live.book);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "books.months", &months_live.months, sizeof months_live.months);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "money.sales_shared", &sales_live.sales, sizeof sales_live.sales);
}

evtest_rc devices_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored) {
    books_answered fixed = *answered;
    evtest_event event;
    evtest_rc result = publish();
    if (result != EVTEST_OK || tail_bytes > SENT_BYTES - sizeof fixed) return result != EVTEST_OK ? result : EVTEST_ARG;
    fixed.text_bytes = (uint16_t)tail_bytes;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (tail_bytes > 0) memcpy(sent + sizeof fixed, tail, tail_bytes);
    event = (evtest_event){.kind = BOOKS_ANSWERED_DEVICES, .len = (uint32_t)sizeof fixed + tail_bytes, .payload = sent,
                           .time_us = (int64_t)1796112000 * MICROSECONDS, .stored = stored};
    return evtest_kit_deliver(&kit, &event);
}

bool devices_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x2233445566778899u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

uint32_t devices_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool devices_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BOOKS_CALL_REPLY) return false;
    return devices_render_payload(payload, head.len, text, is_error);
}

const char *devices_text(const books_answered *answered, bool *is_error) {
    core_str_t text;
    if (devices_deliver(answered, "", 0, false) != EVTEST_OK || !devices_rendered(&text, is_error)) return "(no reply)";
    return rendered;
}

const char *devices_says(const books_answered *answered) {
    bool is_error = true;
    return devices_text(answered, &is_error);
}

bool devices_error_is(const books_answered *answered, const char *tail, const char *expected) {
    core_str_t text;
    bool is_error = false;
    if (devices_deliver(answered, tail, (uint32_t)strlen(tail), false) != EVTEST_OK || !devices_rendered(&text, &is_error)) {
        return false;
    }
    return is_error && strcmp(rendered, expected) == 0;
}

bool devices_broken_reply(const books_answered *answered, const char *tail, bool stored) {
    core_str_t text;
    bool is_error = false;
    if (devices_deliver(answered, tail, (uint32_t)strlen(tail), stored) != EVTEST_OK ||
        !devices_rendered(&text, &is_error)) {
        return false;
    }
    return is_error && strcmp(rendered, devices_not_available) == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    devices_capture *capture = out->host;
    capture->reserves++;
    if (len > sizeof capture->bytes) return NULL;
    capture->reserved_kind = kind;
    capture->reserved_bytes = len;
    return capture->bytes;
}

static void direct_commit(ev_out *out) {
    devices_capture *capture = out->host;
    capture->commits++;
}

void devices_direct_run(const books_answered *answered, const devices_direct *given, devices_capture *capture) {
    const ev_view_read reads[3] = {
        {.state = given->without_fiscal ? NULL : &fiscal_live.book, .bytes = sizeof fiscal_live.book},
        {.state = given->without_months ? NULL : &months_live.months, .bytes = sizeof months_live.months},
        {.state = given->without_sales ? NULL : &sales_live.sales, .bytes = sizeof sales_live.sales}};
    ev_view view = {.tail = given->tail, .tail_bytes = given->tail_bytes, .reads = reads, .read_count = 3};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = capture};
    ev_head head = {.len = (uint32_t)sizeof *answered + given->tail_bytes, .kind = BOOKS_ANSWERED_DEVICES, .seq = 1};
    memset(capture, 0, sizeof *capture);
    view_devices_module.handlers[0].handle(&view, &head, (const unsigned char *)answered, &out);
}

static devices_report_seed seed_of(uint8_t device, uint8_t kind, const char *month) {
    devices_report_seed seed = {.device = device, .kind = kind, .month = month};
    if (kind == BOOKS_REPORT_VAT) {
        seed.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
        seed.rates[FISCAL_GROUP_V] = FISCAL_RATE_STANDARD;
        seed.rates[FISCAL_GROUP_G] = 900;
    }
    return seed;
}

static bool november_bar(void) {
    devices_report_seed october_payments = seed_of(DEVICES_BAR, BOOKS_REPORT_PAYMENTS, "2026-10-01");
    devices_report_seed october_vat = seed_of(DEVICES_BAR, BOOKS_REPORT_VAT, "2026-10-01");
    devices_report_seed november_vat = seed_of(DEVICES_BAR, BOOKS_REPORT_VAT, "2026-11-01");
    memcpy(october_payments.amounts, (int64_t[BOOKS_AMOUNTS]){190000, 300000, 0, 490000, 0}, sizeof october_payments.amounts);
    memcpy(october_vat.amounts, (int64_t[BOOKS_AMOUNTS]){0, 490000, 0, 0, 81667}, sizeof october_vat.amounts);
    memcpy(november_vat.amounts, (int64_t[BOOKS_AMOUNTS]){21030, 520440, 0, 0, 86740}, sizeof november_vat.amounts);
    october_payments.file = 1290;
    october_payments.flags = BOOKS_REPORT_CHECKED;
    october_vat.file = 1291;
    october_vat.flags = BOOKS_REPORT_CHECKED;
    november_vat.file = 1403;
    november_vat.review = 3;
    return devices_report(&october_payments) && devices_report(&october_vat) && devices_report(&november_vat);
}

bool devices_door(void) {
    devices_device_seed door = {.label = "door-1", .serial = "XD000201", .memory = "02000201", .vendor = BOOKS_VENDOR_DATECS,
                                .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_NONE, .from = "2026-02-01"};
    uint8_t door_id = devices_device(&door);
    devices_report_seed october_payments = seed_of(door_id, BOOKS_REPORT_PAYMENTS, "2026-10-01");
    devices_report_seed october_vat = seed_of(door_id, BOOKS_REPORT_VAT, "2026-10-01");
    devices_report_seed november_payments = seed_of(door_id, BOOKS_REPORT_PAYMENTS, "2026-11-01");
    devices_report_seed november_vat = seed_of(door_id, BOOKS_REPORT_VAT, "2026-11-01");
    memcpy(october_payments.amounts, (int64_t[BOOKS_AMOUNTS]){100000, 0, 0, 100000, 0}, sizeof october_payments.amounts);
    memcpy(october_vat.amounts, (int64_t[BOOKS_AMOUNTS]){0, 100000, 0, 0, 16667}, sizeof october_vat.amounts);
    memcpy(november_payments.amounts, (int64_t[BOOKS_AMOUNTS]){152040, 131020, 0, 283060, 0}, sizeof november_payments.amounts);
    memcpy(november_vat.amounts, (int64_t[BOOKS_AMOUNTS]){0, 283060, 0, 0, 47177}, sizeof november_vat.amounts);
    devices_report_seed *all[4] = {&october_payments, &october_vat, &november_payments, &november_vat};
    if (door_id == 0u) return false;
    for (size_t index = 0; index < 4; index++) {
        all[index]->source = BOOKS_REPORT_ZSUM;
        all[index]->first_z = index < 2 ? 160 : 191;
        all[index]->last_z = index < 2 ? 190 : 220;
        all[index]->z_count = index < 2 ? 31 : 30;
        if (!devices_report(all[index])) return false;
    }
    return true;
}

bool devices_november(void) {
    devices_device_seed bar = {.label = "bar-1", .serial = "XB000101", .memory = "50000101", .vendor = BOOKS_VENDOR_DAISY,
                               .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_POS, .pos_register = 2,
                               .from = "2025-06-01"};
    devices_sale sale = {.night = "2026-11-14", .register_kind = BOOKS_REGISTER_BAR, .cash = 211650, .card = 329520, .tip = 21030};
    devices_sale refund = {.night = "2026-11-14", .register_kind = BOOKS_REGISTER_BAR, .cash = 1200, .refund = true};
    return devices_open() && devices_device(&bar) == DEVICES_BAR && devices_door() && november_bar() && devices_receipt(&sale) &&
           devices_receipt(&refund);
}

const char *devices_joined(const char *const *parts, size_t count) {
    static char joined[TEXT_JOINED];
    joined[0] = 0;
    for (size_t part = 0; part < count; part++) {
        if (strlen(joined) + strlen(parts[part]) < sizeof joined) strcat(joined, parts[part]);
    }
    return joined;
}
