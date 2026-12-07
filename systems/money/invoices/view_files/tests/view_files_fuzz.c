#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/view_files/tests/view_files_fuzz_world.h"
#include "systems/money/invoices/view_files/tests/view_files_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { SEED_BYTES = 8, TAIL_CAP = 400, STORED_MAX = 4, PAYLOAD_CAP = 512 };

static const char *const argument_texts[] = {"", "offset: give a whole number from 0 to 8192.", "x", "\x01\xFF\n", "md5: wrong."};
static const char *const paths[] = {"", "inbox/scan.pdf", "p", "\xD0\x92\xD0\xB5", "a/b/c/d/e/f"};
static const char *const drives[] = {"", "1Fill10000000", "1Fill10000001", "Other_Copy-2", "D"};

static fmodel_text expected;
static bool expected_error;
static unsigned char tail[TAIL_CAP];
static vfb_direct_run direct_run;
static bool opened;
static const invoices_answered_files *current;
static uint32_t current_tail;

static void require(bool holds, const char *what) {
    if (holds) return;
    (void)fprintf(stderr, "REQUIRE failed: %s\n", what);
    abort();
}

static void fold_stored(fuzz_random *random) {
    static _Alignas(8) unsigned char payload[PAYLOAD_CAP];
    const ev_selector *selector = &money_invoices_module.selectors[0];
    const ev_fold *fold = &selector->folds[view_files_fuzz_below(random, selector->fold_count)];
    uint32_t bytes = fold->entry->fixed_bytes;
    ev_head head = {.kind = fold->kind, .seq = 1, .time_us = 1, .len = bytes};
    require(bytes <= sizeof payload, "fold payload size");
    memset(payload, 0, bytes);
    for (uint32_t offset = 0; offset + 4u <= bytes; offset += 4u) {
        uint32_t value = view_files_fuzz_below(random, 3) == 0 ? (uint32_t)view_files_fuzz_next(random) : view_files_fuzz_below(random, 20);
        memcpy(payload + offset, &value, sizeof value);
    }
    if (evcat_layout(fold->entry, payload, bytes) == EVCAT_VALID) fold->fold(vfb_invoices(), &head, payload);
}

static uint32_t pick_invoice(fuzz_random *random, const fuzz_extent *extent) {
    const uint32_t picks[] = {0, 1, 2, 3, extent->records, extent->records + 1u, 8192u, UINT32_MAX};
    return view_files_fuzz_below(random, 3) == 0 ? picks[view_files_fuzz_below(random, sizeof picks / sizeof picks[0])]
            : 1u + view_files_fuzz_below(random, extent->records + 1u);
}

static uint8_t stray(fuzz_random *random, uint8_t usual, uint32_t wide) {
    return view_files_fuzz_below(random, 8) == 0 ? (uint8_t)view_files_fuzz_below(random, wide) : usual;
}

static void fill_numbers(fuzz_random *random, invoices_answered_files *answered, const fuzz_extent *extent) {
    uint16_t tool = answered->call.ticket.tool;
    answered->invoice = tool == 1u && view_files_fuzz_below(random, 8) != 0 ? 0u : pick_invoice(random, extent);
    answered->offset = view_files_fuzz_below(random, 4) == 0 ? (uint32_t)view_files_fuzz_next(random) : view_files_fuzz_below(random, 4);
    answered->include_unreadable = stray(random, (uint8_t)(tool == 1u ? view_files_fuzz_below(random, 2) : 0u), 4);
    answered->result = stray(random, (uint8_t)(tool == 1u ? 0u : 1u + view_files_fuzz_below(random, 2)), 4);
    answered->reading_state = stray(random, (uint8_t)(tool == 2u ? 2u + view_files_fuzz_below(random, 4) : 0u), 8);
}

static void fill_reasons(fuzz_random *random, invoices_answered_files *answered) {
    bool quiet = answered->call.ticket.tool == 1u && view_files_fuzz_below(random, 8) != 0;
    uint32_t wide = view_files_fuzz_below(random, 4) == 0 ? 256u : 8u;
    answered->refusal = quiet ? 0u : (uint8_t)view_files_fuzz_skewed(random, 8, 256, 19);
    answered->flags = quiet ? 0u : (uint8_t)view_files_fuzz_below(random, wide);
}

static invoices_answered_files make_answered(fuzz_random *random, const fuzz_extent *extent) {
    uint16_t tool = (uint16_t)(view_files_fuzz_below(random, 10) == 0 ? view_files_fuzz_below(random, 14) : view_files_fuzz_below(random, 3));
    uint8_t outcome = (uint8_t)(tool == 1u ? 1u : 2u + view_files_fuzz_below(random, 2));
    invoices_answered_files answered = vfb_answered(tool, outcome);
    if (view_files_fuzz_below(random, 6) == 0) outcome = (uint8_t)view_files_fuzz_below(random, 8);
    if (view_files_fuzz_below(random, 12) == 0) outcome = INVOICES_OUTCOME_BAD_ARGUMENTS;
    answered.outcome = outcome;
    fill_numbers(random, &answered, extent);
    fill_reasons(random, &answered);
    return answered;
}

static uint32_t skew_tail(fuzz_random *random, uint32_t total) {
    if (view_files_fuzz_below(random, 16) != 0) return total;
    return total == 0 || view_files_fuzz_below(random, 2) == 0 ? total + 1u : total - 1u;
}

static size_t put_part(const char *part, size_t used) {
    size_t length = strlen(part);
    memcpy(tail + used, part, length);
    return length;
}

static uint32_t fill_tail(fuzz_random *random, invoices_answered_files *answered) {
    const char *argument = argument_texts[view_files_fuzz_below(random, sizeof argument_texts / sizeof argument_texts[0])];
    const char *path = paths[view_files_fuzz_below(random, sizeof paths / sizeof paths[0])];
    const char *drive = drives[view_files_fuzz_below(random, sizeof drives / sizeof drives[0])];
    bool arguments = answered->outcome == INVOICES_OUTCOME_BAD_ARGUMENTS || view_files_fuzz_below(random, 20) == 0;
    bool files = (answered->call.ticket.tool == 0u && answered->outcome != INVOICES_OUTCOME_BAD_ARGUMENTS) || view_files_fuzz_below(random, 20) == 0;
    size_t text_bytes = arguments ? put_part(argument, 0) : 0u;
    size_t path_bytes = files ? put_part(path, text_bytes) : 0u;
    size_t drive_bytes = files ? put_part(drive, text_bytes + path_bytes) : 0u;
    answered->text_bytes = (uint16_t)text_bytes;
    answered->path_len = (uint16_t)path_bytes;
    answered->drive_id_len = (uint16_t)drive_bytes;
    return skew_tail(random, (uint32_t)(text_bytes + path_bytes + drive_bytes));
}

static void compare(const fmodel_text *want, bool want_error, const core_str_t *shown, bool is_error) {
    bool same = shown->len == want->len && is_error == want_error && (want->len == 0 || memcmp(shown->ptr, want->bytes, want->len) == 0);
    if (same) return;
    (void)fprintf(stderr, "tool %u outcome %u text %u path %u drive %u tail %u invoice %u refusal %u result %u\n", (unsigned)current->call.ticket.tool,
                  (unsigned)current->outcome, (unsigned)current->text_bytes, (unsigned)current->path_len, (unsigned)current->drive_id_len,
                  current_tail, (unsigned)current->invoice, (unsigned)current->refusal, (unsigned)current->result);
    (void)fprintf(stderr, "MISMATCH want error %d:\n%.*s\n---- got error %d:\n%.*s\n----\n", want_error, (int)want->len, want->bytes,
                  is_error, (int)shown->len, shown->ptr);
    abort();
}

static int32_t today_of(int64_t now_us) {
    int64_t seconds = now_us == INT64_MIN ? 0 : now_us / 1000000;
    int64_t clamped = seconds < 0 ? 0 : (seconds > (int64_t)84005 * 86400 ? (int64_t)84005 * 86400 : seconds);
    return eutime_local_day(clamped, 7200);
}

static int64_t run_direct(const invoices_answered_files *answered, uint32_t tail_bytes, fuzz_random *random) {
    fmodel_world world = {.invoices = vfb_invoices(), .ledger = vfb_ledger(), .bank = vfb_bank(), .venue = vfb_venue()};
    fmodel_call call = {.world = &world, .answered = answered, .tail = tail, .tail_bytes = tail_bytes};
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    int64_t now_us = view_files_fuzz_world_now(random);
    uint32_t missing = view_files_fuzz_below(random, 24) == 0 ? 1u + view_files_fuzz_below(random, 4) : 0u;
    world.today = today_of(now_us);
    expected.len = 0;
    current = answered;
    current_tail = tail_bytes;
    vfb_set_time_us(now_us);
    expected_error = true;
    call.bound = missing == 0;
    direct_run.reads_missing = missing;
    vfb_direct(answered, (const char *)tail, tail_bytes, &direct_run);
    (void)fmodel_reply(&call, &expected, &expected_error);
    require(vfb_direct_text(&direct_run, &shown, &is_error), "direct reply");
    compare(&expected, expected_error, &shown, is_error);
    return now_us;
}

static void run_kit(const invoices_answered_files *answered, uint32_t tail_bytes, int64_t now_us) {
    fmodel_world world = {.invoices = vfb_invoices(), .ledger = vfb_ledger(), .bank = vfb_bank(), .venue = vfb_venue()};
    fmodel_call call = {.world = &world, .answered = answered, .tail = tail, .tail_bytes = tail_bytes, .bound = true};
    core_str_t shown = {NULL, 0};
    bool is_error = false;
    world.today = today_of(now_us);
    expected.len = 0;
    expected_error = true;
    (void)fmodel_reply(&call, &expected, &expected_error);
    vfb_set_time_us(now_us);
    if (vfb_deliver_bytes(answered, tail, tail_bytes) != EVTEST_OK || !vfb_rendered(&shown, &is_error)) return;
    compare(&expected, expected_error, &shown, is_error);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_extent extent;
    fuzz_random random = {.state = 0};
    invoices_answered_files answered;
    uint32_t tail_bytes;
    uint32_t folds;
    int64_t now_us;
    if (size < SEED_BYTES) return 0;
    if (!opened) {
        require(vfb_open(), "open");
        opened = true;
    }
    memcpy(&random.state, data, SEED_BYTES);
    for (size_t position = SEED_BYTES; position < size && position < SEED_BYTES + 8u; position++) random.state = random.state * 31u + data[position];
    extent = view_files_fuzz_world_records(&random);
    folds = view_files_fuzz_below(&random, STORED_MAX + 1u);
    for (uint32_t folded = 0; folded < folds; folded++) fold_stored(&random);
    view_files_fuzz_world_extremes(&random, &extent);
    answered = make_answered(&random, &extent);
    tail_bytes = fill_tail(&random, &answered);
    now_us = run_direct(&answered, tail_bytes, &random);
    if (view_files_fuzz_below(&random, 64) == 0) run_kit(&answered, tail_bytes, now_us);
    view_files_fuzz_world_clear(&extent);
    return 0;
}
