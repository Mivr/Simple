#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/labourwatch/tests/labourwatch_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { NOTIFY_SLOTS = 3, PATHS = 16, KIT_PATH = 15, DELIVERIES = 3, TITLE_ROOM = 40, PACKED_BYTES = 128, AREA_BYTES = 65536,
       JOURNAL_BYTES = 1048576 };

static bool world_built;
static labourwatch_raises model_raises;
static _Alignas(8) unsigned char packed[PACKED_BYTES];
static _Alignas(8) unsigned char kit_area[AREA_BYTES];
static _Alignas(8) unsigned char kit_journal[JOURNAL_BYTES];
static labourwatch_state kit_state;
static ev_module kit_variant;
static evtest_kit fold_kit;

static void require(bool holds) {
    if (!holds) abort();
}

static void require_same(void) {
    require(memcmp(&model_raises, direct_raises(), sizeof model_raises) == 0);
}

static uint32_t pack_notify(fuzz_reader *input, const model_fold_input *fold) {
    notify_raise raise = {.kind = fold->kind, .night = (int32_t)labourwatch_fuzz_u32(input), .amount_cents = (int64_t)labourwatch_fuzz_u64(input)};
    raise.title_bytes = (uint16_t)(labourwatch_fuzz_byte(input) % TITLE_ROOM);
    memcpy(raise.subject, fold->subject, NOTIFY_SUBJECT_BYTES);
    memcpy(packed, &raise, sizeof raise);
    memset(packed + sizeof raise, 'T', raise.title_bytes);
    return (uint32_t)sizeof raise + raise.title_bytes;
}

static uint32_t pack_fold(fuzz_reader *input, const model_fold_input *fold, uint16_t *kind) {
    notify_rejected rejected = {.notification = labourwatch_fuzz_u32(input), .kind = fold->kind, .reason = labourwatch_fuzz_byte(input)};
    staff_raise_refusal refused = {.kind = fold->kind};
    *kind = (uint16_t)(DIRECT_RAISE_SLOT + fold->record);
    if (fold->record == MODEL_RAISE || fold->record == MODEL_OPENED) return pack_notify(input, fold);
    if (fold->record == MODEL_REJECTED) {
        memcpy(rejected.subject, fold->subject, NOTIFY_SUBJECT_BYTES);
        memcpy(packed, &rejected, sizeof rejected);
        return sizeof rejected;
    }
    *kind = STAFF_RAISE_REFUSED;
    refused.reserved[0] = labourwatch_fuzz_byte(input) % 8u == 0u ? 1u : 0u;
    memcpy(refused.subject, fold->subject, NOTIFY_SUBJECT_BYTES);
    memcpy(packed, &refused, sizeof refused);
    return sizeof refused;
}

static void direct_fold_one(fuzz_reader *input) {
    model_fold_input fold;
    uint16_t kind = 0;
    uint32_t bytes;
    fuzz_fold_input(input, &fold);
    bytes = pack_fold(input, &fold, &kind);
    require(direct_fold_seq(kind, packed, bytes, fold.seq));
    model_fold(&model_raises, &fold);
    require_same();
}

static model_world world_now(void) {
    return (model_world){direct_book(), direct_roster(), direct_calendar(), direct_money(), &model_raises,
                         direct_instance()->view.system};
}

static void deliver_tick(int64_t time_us) {
    model_world world = world_now();
    model_raise expected = model_tick(&world, time_us);
    clock_tick tick = {.missed = 0, .reserved = 0};
    notify_raise raise;
    ev_head head;
    const unsigned char *payload = NULL;
    require(labourwatch_direct_handle(STAFF_CLOCK_TICK, &tick, sizeof tick, time_us) && labourwatch_direct_sound());
    require(labourwatch_direct_total() == (expected.raised ? 1u : 0u));
    if (!expected.raised) return;
    require(direct_output(DIRECT_RAISE_SLOT, 0, &head, &payload));
    memcpy(&raise, payload, sizeof raise);
    require(raise.kind == expected.kind && memcmp(raise.subject, expected.subject, NOTIFY_SUBJECT_BYTES) == 0);
    require(raise.night == expected.night && raise.amount_cents == 0 && raise.title_bytes == expected.title_bytes);
    require(head.len == sizeof raise + raise.title_bytes);
    require(memcmp(payload + sizeof raise, expected.title, expected.title_bytes) == 0);
}

static void deliver_refusal(fuzz_reader *input) {
    model_world world = world_now();
    ev_step_refused refusal = {.at_seq = 9, .origin_seq = fuzz_seq(input), .kind = 9, .emit_kind = 9};
    model_raise expected;
    staff_raise_refusal refused;
    ev_head head;
    const unsigned char *payload = NULL;
    refusal.origin_system = labourwatch_fuzz_byte(input) % 4u == 3u ? (uint16_t)labourwatch_fuzz_byte(input) : world.system;
    if (labourwatch_fuzz_byte(input) % 8u == 7u) refusal.origin_seq = 0;
    expected = model_refusal(&world, &refusal);
    require(labourwatch_direct_handle(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, labourwatch_bench_us(bench_noon("2026-11-30"))));
    require(labourwatch_direct_sound() && labourwatch_direct_total() == (expected.raised ? 1u : 0u));
    if (!expected.raised) return;
    require(direct_output(STAFF_RAISE_REFUSED, 0, &head, &payload));
    memcpy(&refused, payload, sizeof refused);
    require(refused.kind == expected.kind && memcmp(refused.subject, expected.subject, NOTIFY_SUBJECT_BYTES) == 0);
}

static void direct_path(fuzz_reader *input) {
    uint32_t stored;
    if (!world_built) require(fuzz_world_build());
    world_built = true;
    labourwatch_direct_reset();
    memset(&model_raises, 0, sizeof model_raises);
    fuzz_fill_raised(input, &model_raises);
    memcpy(direct_raises(), &model_raises, sizeof model_raises);
    stored = labourwatch_fuzz_byte(input) % (FUZZ_STORED_MAX + 1u);
    for (uint32_t record = 0; record < stored; record++) direct_fold_one(input);
    switch (labourwatch_fuzz_byte(input) % DELIVERIES) {
    case 0: deliver_tick(fuzz_time_us(input)); break;
    case 1: deliver_refusal(input); break;
    default: direct_fold_one(input); break;
    }
    require_same();
}

static bool kit_open(void) {
    static const ev_instance instances[] = {{.module = &kit_variant, .state = &kit_state, .state_bytes = sizeof kit_state}};
    static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                           .instance_count = 1};
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .foreign = &venue_foreign,
                            .module = "staff.labourwatch", .area = kit_area, .area_bytes = sizeof kit_area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = kit_journal, .journal_bytes = sizeof kit_journal};
    kit_variant = labourwatch_module;
    kit_variant.handlers = NULL;
    kit_variant.handler_count = 0;
    kit_variant.reads = NULL;
    kit_variant.read_count = 0;
    kit_variant.slot_count = NOTIFY_SLOTS;
    kit_variant.scratch_bytes = 0;
    return evtest_kit_open(&fold_kit, &config, &extra, NULL) == EVTEST_OK;
}

static uint16_t kit_kind(uint16_t direct_kind) {
    if (direct_kind == STAFF_RAISE_REFUSED) return STAFF_RAISE_REFUSED;
    return (uint16_t)(VENUE_FOREIGN_NOTIFY_RAISE + (direct_kind - DIRECT_RAISE_SLOT));
}

static void kit_fold_one(fuzz_reader *input, bool stored) {
    model_fold_input fold;
    uint16_t kind = 0;
    evtest_event event = {.payload = packed, .time_us = labourwatch_bench_us(bench_noon("2026-11-20")), .stored = stored};
    evtest_rc result;
    fuzz_fold_input(input, &fold);
    event.len = pack_fold(input, &fold, &kind);
    event.kind = kit_kind(kind);
    fold.seq = evtest_next_seq(&fold_kit.bench);
    result = evtest_kit_fold(&fold_kit, &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) model_fold(&model_raises, &fold);
}

static void kit_path(fuzz_reader *input) {
    uint32_t stored = labourwatch_fuzz_byte(input) % (FUZZ_STORED_MAX + 1u);
    require(kit_open());
    memset(&model_raises, 0, sizeof model_raises);
    for (uint32_t record = 0; record < stored; record++) kit_fold_one(input, true);
    kit_fold_one(input, labourwatch_fuzz_byte(input) % 2u == 0u);
    require(memcmp(&model_raises, evtest_state(&fold_kit.bench, "staff.labourwatch_raises", NULL),
                   sizeof model_raises) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader input = {.data = data, .size = size, .place = 0};
    if (labourwatch_fuzz_byte(&input) % PATHS == KIT_PATH) {
        kit_path(&input);
        return 0;
    }
    direct_path(&input);
    return 0;
}
