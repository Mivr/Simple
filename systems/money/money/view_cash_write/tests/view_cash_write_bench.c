#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/ask_cash/ask_cash.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/money/ledger/ledger.h"

enum {
    AREA_BYTES = 262144,
    JOURNAL_BYTES = 16777216,
    SENT_BYTES = CALL_REQUEST_BYTES + 4096,
    ANSWER_BYTES = MONEY_ANSWERED_WRITE_BYTES + CWB_TEXT_MAX,
    REPEAT_BYTES = 16384,
    SYSTEM_NUMBER = 2,
    SLOT_NUMBER = 3,
    FACT_BYTES = 2048,
    SEED_UTC_HOUR = 20,
    HEAD_ROWS = 64,
    HEAD_POOL = 65536,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60,
    MICROSECONDS = 1000000
};

static const uint64_t REPLY_CONN = 0x2233445566778899u;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_cash_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char answer[ANSWER_BYTES];
static _Alignas(8) unsigned char fact[FACT_BYTES];
static char repeated[REPEAT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static money_ledger_shared_state ledger_live;
static money_sales_shared_state sales_live;
static money_venue_state venue_live;
static money_ledger_shared_ledger staged_ledger;
static money_sales_shared_sales staged_sales;
static money_venue_venue staged_venue;
static evtest_kit kit;
static int64_t now_us;
static uint32_t caller = CWB_ANA;
static cwb_direct_run direct_state;

static const ev_instance shared[] = {
    {.module = &money_ledger_shared_module, .state = &ledger_live, .state_bytes = sizeof ledger_live},
    {.module = &money_sales_shared_module, .state = &sales_live, .state_bytes = sizeof sales_live},
    {.module = &money_venue_module, .state = &venue_live, .state_bytes = sizeof venue_live},
};

static const ev_instance instances[] = {
    {.module = &ask_cash_module},
    {.module = &ledger_module},
    {.module = &view_cash_write_module},
};

static const ev_subsystem subsystem = {.name = "money", .catalog = &money_catalog, .instances = instances,
                                       .instance_count = 3};

static const ev_kind_ref inputs[] = {{MONEY_CALL_ASKED, &call_asked_entry}};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 3,
                            .module = "money.view_cash_write", .foreign = &money_foreign, .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs, .input_count = 1};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void stage_people(void) {
    static const char *const names[] = {"Ana Petrova", "Boris Kolev", "Вера Иванова", ""};
    for (uint32_t index = 0; index < 4u; index++) {
        money_venue_person *person = &staged_venue.people.person[index];
        person->number = index + 1u;
        person->active = 1;
        memcpy(person->name, names[index], strlen(names[index]));
    }
    staged_venue.people.n_people = 4;
}

bool cwb_publish(void) {
    if (evtest_kit_preset(&kit, "money.ledger_shared", &staged_ledger, sizeof staged_ledger) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "money.sales_shared", &staged_sales, sizeof staged_sales) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "money.venue", &staged_venue, sizeof staged_venue) == EVTEST_OK;
}

void cwb_stage_clear(void) {
    memset(&staged_ledger, 0, sizeof staged_ledger);
}

static bool ledger_is_small(const money_ledger_shared_ledger *ledger) {
    return ledger->n_entries <= HEAD_ROWS && ledger->n_counts <= HEAD_ROWS && ledger->n_voids <= HEAD_ROWS &&
           ledger->pool_used <= HEAD_POOL;
}

static void clear_ledger(void) {
    money_ledger_shared_ledger *ledger = &staged_ledger;
    if (!ledger_is_small(ledger)) {
        memset(ledger, 0, sizeof *ledger);
        return;
    }
    memset(ledger->entries, 0, HEAD_ROWS * sizeof ledger->entries[0]);
    memset(ledger->counts, 0, HEAD_ROWS * sizeof ledger->counts[0]);
    memset(ledger->voids, 0, HEAD_ROWS * sizeof ledger->voids[0]);
    memset(ledger->order, 0, 2u * HEAD_ROWS * sizeof ledger->order[0]);
    memset(ledger->entry_text, 0, HEAD_ROWS * sizeof ledger->entry_text[0]);
    memset(ledger->count_text, 0, HEAD_ROWS * sizeof ledger->count_text[0]);
    memset(ledger->void_text, 0, HEAD_ROWS * sizeof ledger->void_text[0]);
    memset(&ledger->n_entries, 0, offsetof(money_ledger_shared_ledger, pool) - offsetof(money_ledger_shared_ledger, n_entries));
    memset(ledger->pool, 0, HEAD_POOL);
}

static void clear_sales(void) {
    money_sales_shared_sales *sales = &staged_sales;
    if (sales->n_nights > HEAD_ROWS || sales->n_kept > HEAD_ROWS) {
        memset(sales, 0, sizeof *sales);
        return;
    }
    memset(sales->nights, 0, HEAD_ROWS * sizeof sales->nights[0]);
    memset(sales->kept, 0, HEAD_ROWS * sizeof sales->kept[0]);
    memset(&sales->taken_up_to_utc, 0, sizeof *sales - offsetof(money_sales_shared_sales, taken_up_to_utc));
}

bool cwb_prepare(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    caller = CWB_ANA;
    clear_ledger();
    clear_sales();
    memset(&staged_venue.people, 0, sizeof staged_venue.people);
    stage_people();
    cwb_now(cwb_local("2026-12-06", 18, 0));
    return true;
}

bool cwb_kit_reset(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return true;
}

bool cwb_open(void) {
    if (!cwb_prepare()) return false;
    return cwb_kit_reset() && cwb_publish();
}

evtest_kit *cwb_kit(void) {
    return &kit;
}

money_ledger_shared_ledger *cwb_staged(void) {
    return &staged_ledger;
}

money_sales_shared_sales *cwb_staged_sales(void) {
    return &staged_sales;
}

money_venue_venue *cwb_staged_venue(void) {
    return &staged_venue;
}

const money_ledger_shared_ledger *cwb_ledger(void) {
    return evtest_state(&kit.bench, "money.ledger_shared", NULL);
}

void cwb_now(int64_t utc) {
    now_us = utc * MICROSECONDS;
}

void cwb_caller(uint32_t person) {
    caller = person;
}

int32_t cwb_day(const char *date) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(date), &day) ? day : 0;
}

int64_t cwb_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(cwb_day(date), hour * HOUR_SECONDS + minute * MINUTE_SECONDS, VIEW_CASH_WRITE_UTC_OFFSET_S);
}

const char *cwb_repeat(const char *piece, uint32_t times) {
    size_t length = strlen(piece);
    size_t used = 0;
    for (uint32_t index = 0; index < times && used + length < sizeof repeated; index++) {
        memcpy(repeated + used, piece, length);
        used += length;
    }
    repeated[used] = '\0';
    return repeated;
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != REPLY_CONN || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

static bool find_reply(core_str_t *text, bool *is_error) {
    uint32_t found = 0;
    ev_head reply_head = {0};
    const unsigned char *reply_payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != MONEY_CALL_REPLY) continue;
        found++;
        reply_head = head;
        reply_payload = payload;
    }
    if (found != 1u) return false;
    return render_payload(reply_payload, reply_head.len, text, is_error);
}

bool cwb_rendered(core_str_t *text, bool *is_error) {
    return find_reply(text, is_error);
}

static call_request call_of(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = REPLY_CONN, .person = caller, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = 0x1112131415161718u, .address = {.system = SYSTEM_NUMBER, .slot = SLOT_NUMBER},
                         .args_bytes = args_bytes};
    return call;
}

const char *cwb_call(uint16_t tool, const char *arguments, bool *is_error) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = call_of(tool, length);
    evtest_event event = {.kind = MONEY_CALL_ASKED, .len = CALL_REQUEST_BYTES + length, .payload = sent,
                          .time_us = now_us};
    core_str_t text;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, &call, sizeof call);
    memcpy(sent + CALL_REQUEST_BYTES, arguments, length);
    if (evtest_kit_step(&kit, &event) != EVTEST_OK) return NULL;
    if (!find_reply(&text, is_error)) return NULL;
    return text.ptr;
}

const char *cwb_ok(uint16_t tool, const char *arguments) {
    bool is_error = true;
    const char *text = cwb_call(tool, arguments, &is_error);
    return is_error ? NULL : text;
}

const char *cwb_line(const char *text, size_t index) {
    static char line[CWB_TEXT_MAX];
    const char *start = text;
    const char *end = NULL;
    for (size_t skipped = 0; skipped < index && start != NULL; skipped++) {
        start = strchr(start, '\n');
        if (start != NULL) start++;
    }
    if (start == NULL) return "";
    end = strchr(start, '\n');
    memcpy(line, start, end == NULL ? strlen(start) : (size_t)(end - start));
    line[end == NULL ? strlen(start) : (size_t)(end - start)] = 0;
    return line;
}

uint8_t cwb_last_reason(void) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        money_ledger_rejected rejected;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != MONEY_LEDGER_REJECTED) continue;
        memcpy(&rejected, payload, sizeof rejected);
        return rejected.reason;
    }
    return 0;
}

static void fold_into(const ev_module *module, void *state, const ev_head *head) {
    const ev_selector *selector = &module->selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == head->kind) selector->folds[index].fold(state, head, fact);
    }
}

static void fold_ledger(uint16_t kind, uint32_t length, int64_t utc) {
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = utc * MICROSECONDS};
    fold_into(&money_ledger_shared_module, &staged_ledger, &head);
}

static uint32_t put_texts(uint32_t used, const char *first, const char *second) {
    uint32_t first_bytes = first == NULL ? 0u : (uint32_t)strlen(first);
    uint32_t second_bytes = second == NULL ? 0u : (uint32_t)strlen(second);
    if (first_bytes > 0u) memcpy(fact + used, first, first_bytes);
    if (second_bytes > 0u) memcpy(fact + used + first_bytes, second, second_bytes);
    return used + first_bytes + second_bytes;
}

cwb_entry cwb_plain(const char *date, uint8_t direction, int32_t amount_cents) {
    cwb_entry entry = {.date = date, .direction = direction, .amount_cents = amount_cents,
                       .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .person = CWB_ANA};
    entry.kind = direction == LEDGER_SHARED_OUT ? LEDGER_SHARED_KIND_EXPENSE : LEDGER_SHARED_KIND_INCOME;
    return entry;
}

uint32_t cwb_stage_entry(const cwb_entry *entry) {
    uint32_t before = staged_ledger.n_entries;
    int64_t utc = entry->utc != 0 ? entry->utc : cwb_local(entry->date, SEED_UTC_HOUR, 0);
    money_ledger_entry_added fixed = {
        .entry = before + 1u, .night = cwb_day(entry->date), .amount_cents = entry->amount_cents,
        .recorded_by = entry->person, .direction = entry->direction, .kind = entry->kind,
        .category = entry->category, .till = entry->till,
        .counterparty_bytes = entry->counterparty == NULL ? 0u : (uint16_t)strlen(entry->counterparty),
        .note_bytes = entry->note == NULL ? 0u : (uint16_t)strlen(entry->note), .flags = entry->flags,
        .text_missing = entry->text_missing};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fold_ledger(MONEY_LEDGER_ENTRY_ADDED, put_texts(sizeof fixed, entry->counterparty, entry->note), utc);
    return staged_ledger.n_entries > before ? staged_ledger.n_entries : 0u;
}

bool cwb_stage_void(uint32_t entry, uint32_t person, int64_t utc, const char *reason) {
    uint32_t before = staged_ledger.n_voids;
    money_ledger_entry_voided fixed = {.entry = entry, .voided_by = person, .number = (uint16_t)(before + 1u),
                                       .reason_bytes = (uint8_t)(reason == NULL ? 0u : strlen(reason))};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fold_ledger(MONEY_LEDGER_ENTRY_VOIDED, put_texts(sizeof fixed, reason, NULL), utc);
    return staged_ledger.n_voids > before;
}

static void stage_correction(const char *date, int64_t difference) {
    cwb_entry entry = cwb_plain(date, difference > 0 ? LEDGER_SHARED_IN : LEDGER_SHARED_OUT,
                                (int32_t)(difference > 0 ? difference : -difference));
    entry.kind = LEDGER_SHARED_KIND_CORRECTION;
    entry.category = LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION;
    entry.flags = LEDGER_SHARED_FLAG_FROM_COUNT;
    (void)cwb_stage_entry(&entry);
}

uint32_t cwb_stage_count(const char *date, int32_t counted_cents, bool settle) {
    uint32_t before = staged_ledger.n_counts;
    int64_t book = money_ledger_shared_balance(&staged_ledger);
    int64_t difference = (int64_t)counted_cents - book;
    bool books = settle && difference != 0;
    money_ledger_count_recorded fixed = {.count = before + 1u, .night = cwb_day(date), .counted_cents = counted_cents,
                                         .recorded_by = CWB_ANA, .book_cents = book,
                                         .correction_entry = books ? staged_ledger.n_entries + 1u : 0u,
                                         .flags = settle ? LEDGER_SHARED_COUNT_SETTLE : 0u};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fold_ledger(MONEY_LEDGER_COUNT_RECORDED, sizeof fixed, cwb_local(date, SEED_UTC_HOUR, 0));
    if (staged_ledger.n_counts == before) return 0;
    if (books) stage_correction(date, difference);
    return staged_ledger.n_counts;
}

static bool fold_sales(uint16_t kind, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = fact, .time_us = now_us};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool cwb_receipts(uint32_t first, uint32_t count, const char *date, const cwb_receipt *receipt) {
    int32_t night = cwb_day(date);
    int64_t complete = eutime_night_start_utc(night, VIEW_CASH_WRITE_UTC_OFFSET_S) + HOUR_SECONDS;
    money_sales_receipt fixed = {.night = night, .complete_utc = complete, .cash_cents = receipt->cash_cents,
                                 .card_cents = receipt->card_cents, .reg = MONEY_REG_BAR,
                                 .status = MONEY_RECEIPT_COMPLETE, .kind = receipt->kind};
    for (uint32_t index = 0; index < count; index++) {
        fixed.receipt = first + index;
        memset(fact, 0, sizeof fact);
        memcpy(fact, &fixed, sizeof fixed);
        if (!fold_sales(MONEY_SALES_RECEIPT_SET, sizeof fixed)) return false;
    }
    return true;
}

bool cwb_totals(const char *date, int64_t bar_cents, int64_t door_cents) {
    money_sales_night_totals fixed = {.night = cwb_day(date), .bar_cents = bar_cents, .door_cents = door_cents};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    return fold_sales(MONEY_SALES_NIGHT_TOTALS_SET, sizeof fixed);
}

bool cwb_taken(int64_t utc) {
    money_sales_mark fixed = {.up_to_utc = utc};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    return fold_sales(MONEY_SALES_TAKEN_UP_TO, sizeof fixed);
}

money_answered_cash_write cwb_answered(uint16_t tool, uint8_t outcome) {
    money_answered_cash_write answered = {.call = call_of(tool, 0), .outcome = outcome};
    return answered;
}

static uint32_t put_answer(const money_answered_cash_write *answered, const char *tail) {
    money_answered_cash_write fixed = *answered;
    uint32_t length = tail == NULL ? 0u : (uint32_t)strlen(tail);
    fixed.text_bytes = (uint16_t)length;
    memset(answer, 0, sizeof answer);
    memcpy(answer, &fixed, sizeof fixed);
    if (length > 0u) memcpy(answer + sizeof fixed, tail, length);
    return (uint32_t)sizeof fixed + length;
}

evtest_rc cwb_answer(const money_answered_cash_write *answered, const char *tail, bool stored) {
    uint32_t length = put_answer(answered, tail);
    evtest_event event = {.kind = MONEY_ANSWERED_CASH_WRITE, .len = length, .payload = answer, .time_us = now_us,
                          .stored = stored};
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc cwb_answer_bytes(const money_answered_cash_write *answered, const unsigned char *tail_bytes, uint32_t length) {
    money_answered_cash_write fixed = *answered;
    evtest_event event = {.kind = MONEY_ANSWERED_CASH_WRITE, .len = (uint32_t)sizeof fixed + length, .payload = answer,
                          .time_us = now_us, .stored = true};
    fixed.text_bytes = (uint16_t)length;
    memset(answer, 0, sizeof answer);
    memcpy(answer, &fixed, sizeof fixed);
    if (length > 0u) memcpy(answer + sizeof fixed, tail_bytes, length);
    return evtest_kit_deliver(&kit, &event);
}

bool cwb_says(const money_answered_cash_write *answered, const char *tail, const char *expected, bool is_error) {
    core_str_t shown;
    bool shown_error = false;
    core_str_t wanted = core_str_from_cstr(expected);
    if (cwb_answer(answered, tail, true) != EVTEST_OK || !find_reply(&shown, &shown_error)) return false;
    if (shown_error != is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    cwb_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    cwb_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    cwb_direct_run *run = out->host;
    static _Alignas(16) unsigned char memory[sizeof(view_cash_write_scratch)];
    *bytes = run->with_scratch ? (uint32_t)sizeof memory : 0u;
    memset(memory, 0, sizeof memory);
    return run->with_scratch ? memory : NULL;
}

const cwb_direct_run *cwb_direct(const cwb_direct_spec *spec) {
    cwb_direct_run *run = &direct_state;
    const ev_view_read held[] = {
        {.state = spec->ledger != NULL ? spec->ledger : cwb_ledger(), .bytes = sizeof(money_ledger_shared_ledger)},
        {.state = spec->sales != NULL ? spec->sales : evtest_state(&kit.bench, "money.sales_shared", NULL),
         .bytes = sizeof(money_sales_shared_sales)},
        {.state = spec->venue != NULL ? spec->venue : evtest_state(&kit.bench, "money.venue", NULL),
         .bytes = sizeof(money_venue_venue)}};
    ev_view view = {.tail = spec->tail, .tail_bytes = spec->tail_bytes, .reads = held,
                    .read_count = (uint16_t)spec->reads};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run, .scratch = direct_scratch};
    ev_head head = {.len = MONEY_ANSWERED_WRITE_BYTES + spec->tail_bytes, .kind = MONEY_ANSWERED_CASH_WRITE, .seq = 1,
                    .time_us = now_us};
    unsigned char payload[MONEY_ANSWERED_WRITE_BYTES];
    memcpy(payload, spec->answered, sizeof payload);
    memset(run, 0, sizeof *run);
    run->with_scratch = spec->with_scratch;
    view_cash_write_module.handlers[0].handle(&view, &head, payload, &out);
    return run;
}

const cwb_direct_run *cwb_direct_plain(const money_answered_cash_write *answered, const char *tail) {
    money_answered_cash_write fixed = *answered;
    cwb_direct_spec spec = {.answered = &fixed, .tail = (const unsigned char *)tail,
                            .tail_bytes = tail == NULL ? 0u : (uint32_t)strlen(tail), .reads = 3, .with_scratch = true};
    fixed.text_bytes = (uint16_t)spec.tail_bytes;
    return cwb_direct(&spec);
}

bool cwb_direct_text(const cwb_direct_run *run, core_str_t *text, bool *is_error) {
    if (run->commits != 1u || run->reserved_kind != MONEY_CALL_REPLY) return false;
    return render_payload(run->bytes, run->reserved_bytes, text, is_error);
}
