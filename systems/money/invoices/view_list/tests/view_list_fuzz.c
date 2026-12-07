#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/view_list/tests/view_list_fuzz_world.h"
#include "systems/money/invoices/view_list/tests/view_list_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { SEED_BYTES = 8, TAIL_CAP = 400, STORED_MAX = 4, PAYLOAD_CAP = 512 };

static const char *const argument_texts[] = {"", "status: give unpaid, paid, all or problems.", "x", "\x01\xFF\n", "to_date: must not be before from_date."};
static const char *const suppliers[] = {"", "Supplier", "supplier a", "204123454", "20412", "LEMON", "zed zinc", "204123459", "N1", "\xD0\x92"};

static model_text expected;
static bool expected_error;
static unsigned char tail[TAIL_CAP];
static vlb_direct_run direct_run;
static bool opened;
static const invoices_answered_list *current;
static uint32_t current_tail;

static void require(bool holds, const char *what) {
    if (holds) return;
    (void)fprintf(stderr, "REQUIRE failed: %s\n", what);
    abort();
}

static void fold_stored(fuzz_random *random) {
    static _Alignas(8) unsigned char payload[PAYLOAD_CAP];
    const ev_selector *selector = &money_invoices_module.selectors[0];
    const ev_fold *fold = &selector->folds[fuzz_below(random, selector->fold_count)];
    uint32_t bytes = fold->entry->fixed_bytes;
    ev_head head = {.kind = fold->kind, .seq = 1, .time_us = 1, .len = bytes};
    require(bytes <= sizeof payload, "fold payload size");
    memset(payload, 0, bytes);
    for (uint32_t offset = 0; offset + 4u <= bytes; offset += 4u) {
        uint32_t value = fuzz_below(random, 3) == 0 ? (uint32_t)view_list_fuzz_next(random) : fuzz_below(random, 20);
        memcpy(payload + offset, &value, sizeof value);
    }
    if (evcat_layout(fold->entry, payload, bytes) == EVCAT_VALID) fold->fold(vlb_invoices(), &head, payload);
}

static uint32_t pick_invoice(fuzz_random *random, const fuzz_extent *extent) {
    const uint32_t picks[] = {0, 1, 2, 3, extent->records, extent->records + 1u, 8192u, UINT32_MAX};
    return fuzz_below(random, 3) == 0 ? picks[fuzz_below(random, sizeof picks / sizeof picks[0])] : 1u + fuzz_below(random, extent->records + 1u);
}

static void fill_numbers(fuzz_random *random, invoices_answered_list *answered) {
    const int32_t picks[] = {0, 20770, 20780, 20788, 20800, 10957, 47481, INT32_MAX, INT32_MIN, 84006};
    answered->status = (uint8_t)(1u + fuzz_skewed(random, 8, 256, 4));
    answered->from_day = fuzz_below(random, 2) == 0 ? 0 : picks[fuzz_below(random, sizeof picks / sizeof picks[0])];
    answered->to_day = fuzz_below(random, 2) == 0 ? 0 : picks[fuzz_below(random, sizeof picks / sizeof picks[0])];
    answered->offset = fuzz_below(random, 4) == 0 ? (uint32_t)view_list_fuzz_next(random) : fuzz_below(random, 4);
    answered->entry = fuzz_skewed(random, 3, 12, 1);
    answered->given = fuzz_below(random, 3) == 0 ? (uint16_t)view_list_fuzz_next(random) : (uint16_t)((1u << fuzz_below(random, 16)) * fuzz_below(random, 2));
    answered->result = (uint8_t)fuzz_skewed(random, 8, 256, 3);
    answered->refusal = (uint8_t)fuzz_skewed(random, 8, 256, 19);
    answered->flags = (uint8_t)fuzz_skewed(random, 8, 256, 8);
    answered->pay_before = (uint8_t)fuzz_skewed(random, 8, 256, 4);
}

static invoices_answered_list make_answered(fuzz_random *random, const fuzz_extent *extent) {
    uint16_t tool = (uint16_t)(fuzz_below(random, 10) == 0 ? fuzz_below(random, 14) : 3u + fuzz_below(random, 6));
    uint8_t outcome = (uint8_t)(fuzz_below(random, 6) == 0 ? fuzz_below(random, 8) : (tool <= 4u ? 1u : 2u + fuzz_below(random, 2)));
    invoices_answered_list answered = vlb_answered(tool, outcome);
    if (fuzz_below(random, 12) == 0) outcome = INVOICES_OUTCOME_BAD_ARGUMENTS;
    answered.outcome = outcome;
    answered.invoice = pick_invoice(random, extent);
    answered.by_md5 = (uint8_t)(fuzz_below(random, 3) == 0 ? 1 : 0);
    for (size_t position = 0; position < sizeof answered.checksum; position++) {
        answered.checksum[position] = fuzz_below(random, 2) == 0 ? vlb_invoices()->records[0].checksum[position] : (uint8_t)view_list_fuzz_next(random);
    }
    fill_numbers(random, &answered);
    return answered;
}

static uint32_t skew_tail(fuzz_random *random, uint32_t total) {
    if (fuzz_below(random, 16) != 0) return total;
    return total == 0 || fuzz_below(random, 2) == 0 ? total + 1u : total - 1u;
}

static uint32_t fill_tail(fuzz_random *random, invoices_answered_list *answered) {
    const char *argument = argument_texts[fuzz_below(random, sizeof argument_texts / sizeof argument_texts[0])];
    const char *supplier = suppliers[fuzz_below(random, sizeof suppliers / sizeof suppliers[0])];
    size_t text_bytes = answered->outcome == INVOICES_OUTCOME_BAD_ARGUMENTS || fuzz_below(random, 20) == 0 ? strlen(argument) : 0u;
    size_t supplier_bytes = answered->call.ticket.tool == 3u || fuzz_below(random, 20) == 0 ? strlen(supplier) : 0u;
    memcpy(tail, argument, text_bytes);
    memcpy(tail + text_bytes, supplier, supplier_bytes);
    answered->text_bytes = (uint16_t)text_bytes;
    answered->supplier_bytes = (uint16_t)supplier_bytes;
    return skew_tail(random, (uint32_t)(text_bytes + supplier_bytes));
}

static void compare(const model_text *want, bool want_error, const core_str_t *shown, bool is_error) {
    bool same = shown->len == want->len && is_error == want_error && (want->len == 0 || memcmp(shown->ptr, want->bytes, want->len) == 0);
    if (same) return;
    (void)fprintf(stderr, "tool %u outcome %u text %u supplier %u tail %u invoice %u refusal %u result %u\n", (unsigned)current->call.ticket.tool,
                  (unsigned)current->outcome, (unsigned)current->text_bytes, (unsigned)current->supplier_bytes, current_tail,
                  (unsigned)current->invoice, (unsigned)current->refusal, (unsigned)current->result);
    (void)fprintf(stderr, "MISMATCH want error %d:\n%.*s\n---- got error %d:\n%.*s\n----\n", want_error, (int)want->len, want->bytes,
                  is_error, (int)shown->len, shown->ptr);
    abort();
}

static int32_t today_of(int64_t now_us) {
    int64_t seconds = now_us == INT64_MIN ? 0 : now_us / 1000000;
    int64_t clamped = seconds < 0 ? 0 : (seconds > (int64_t)84005 * 86400 ? (int64_t)84005 * 86400 : seconds);
    return eutime_local_day(clamped, 7200);
}

static int64_t run_direct(const invoices_answered_list *answered, uint32_t tail_bytes, fuzz_random *random) {
    model_world world = {.invoices = vlb_invoices(), .ledger = vlb_ledger(), .bank = vlb_bank(), .venue = vlb_venue()};
    model_call call = {.world = &world, .answered = answered, .tail = tail, .tail_bytes = tail_bytes};
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    int64_t now_us = fuzz_world_now(random);
    uint32_t missing = fuzz_below(random, 24) == 0 ? 1u + fuzz_below(random, 4) : 0u;
    bool scratch = fuzz_below(random, 24) != 0;
    world.today = today_of(now_us);
    expected.len = 0;
    current = answered;
    current_tail = tail_bytes;
    vlb_set_time_us(now_us);
    expected_error = true;
    call.bound = missing == 0 && scratch;
    (void)view_list_model_reply(&call, &expected, &expected_error);
    direct_run.reads_missing = missing;
    direct_run.with_scratch = scratch;
    vlb_direct(answered, (const char *)tail, tail_bytes, &direct_run);
    require(vlb_direct_text(&direct_run, &shown, &is_error), "direct reply");
    compare(&expected, expected_error, &shown, is_error);
    return now_us;
}

static void run_kit(const invoices_answered_list *answered, uint32_t tail_bytes, int64_t now_us) {
    model_world world = {.invoices = vlb_invoices(), .ledger = vlb_ledger(), .bank = vlb_bank(), .venue = vlb_venue()};
    model_call call = {.world = &world, .answered = answered, .tail = tail, .tail_bytes = tail_bytes, .bound = true};
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    world.today = today_of(now_us);
    expected.len = 0;
    expected_error = true;
    (void)view_list_model_reply(&call, &expected, &expected_error);
    vlb_set_time_us(now_us);
    if (vlb_deliver_bytes(answered, tail, tail_bytes) != EVTEST_OK || !vlb_rendered(&shown, &is_error)) return;
    compare(&expected, expected_error, &shown, is_error);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_extent extent;
    fuzz_random random = {.state = 0};
    invoices_answered_list answered;
    uint32_t tail_bytes;
    uint32_t folds;
    int64_t now_us;
    if (size < SEED_BYTES) return 0;
    if (!opened) {
        require(vlb_open(), "open");
        opened = true;
    }
    memcpy(&random.state, data, SEED_BYTES);
    for (size_t position = SEED_BYTES; position < size && position < SEED_BYTES + 8u; position++) random.state = random.state * 31u + data[position];
    extent = fuzz_world_records(&random);
    folds = fuzz_below(&random, STORED_MAX + 1u);
    for (uint32_t folded = 0; folded < folds; folded++) fold_stored(&random);
    fuzz_world_extremes(&random, &extent);
    answered = make_answered(&random, &extent);
    tail_bytes = fill_tail(&random, &answered);
    now_us = run_direct(&answered, tail_bytes, &random);
    if (fuzz_below(&random, 64) == 0) run_kit(&answered, tail_bytes, now_us);
    fuzz_world_clear(&extent);
    return 0;
}
