#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/changes/tests/changes_direct.h"
#include "systems/money/pos/changes/tests/changes_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct fuzz_outputs {
    uint32_t count;
    uint16_t kinds[MODEL_RECORDS];
    uint32_t lengths[MODEL_RECORDS];
    const unsigned char *payloads[MODEL_RECORDS];
} fuzz_outputs;

static items_menu bases[FUZZ_VARIANTS];
static items_menu work;
static bool seeded[FUZZ_VARIANTS];
static direct_sink sink;
static model_outputs want;
static fuzz_outputs seen;
static _Alignas(8) unsigned char payload[FUZZ_PAYLOAD_BYTES];

static void fold(uint16_t kind, const unsigned char *bytes, uint32_t length) {
    const ev_selector *selector = &items_module.selectors[0];
    ev_head head = {.kind = kind, .len = length, .seq = 1, .time_us = 1};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&work, &head, bytes);
    }
}

static void fold_stored(const uint8_t *record) {
    fuzz_input input;
    const ev_entry *entry;
    if (!changes_fuzz_stored(record, payload, &input)) return;
    entry = evcat_entry(&pos_catalog, input.kind);
    changes_fuzz_require(entry != NULL);
    if (evcat_layout(entry, payload, input.bytes) == EVCAT_VALID) fold(input.kind, payload, input.bytes);
}

static void prepare(unsigned variant) {
    if (!seeded[variant]) {
        changes_fuzz_require(changes_bench_open());
        fuzz_seed(&bases[variant], variant);
        seeded[variant] = true;
    }
    memcpy(&work, &bases[variant], sizeof work);
}

static void through_direct(const fuzz_input *input) {
    direct_call call = {.kind = input->kind, .payload = payload, .payload_bytes = input->bytes, .menu = &work};
    changes_direct_run(&call, &sink);
    seen.count = sink.commits;
    for (uint32_t index = 0; index < sink.commits && index < MODEL_RECORDS; index++) {
        seen.kinds[index] = sink.kinds[index];
        seen.lengths[index] = sink.lengths[index];
        seen.payloads[index] = sink.bytes[index];
    }
}

static bool through_kit(const fuzz_input *input) {
    ev_head head;
    changes_fuzz_require(changes_bench_open());
    memcpy(changes_bench_image(), &work, sizeof work);
    changes_fuzz_require(changes_bench_preset_image());
    if (bench_step(input->kind, payload, input->bytes) != EVTEST_OK) return false;
    seen.count = changes_bench_outputs();
    for (uint32_t index = 0; index < seen.count && index < MODEL_RECORDS; index++) {
        changes_fuzz_require(evtest_output(&changes_bench_kit()->bench, index, &head, &seen.payloads[index]));
        seen.kinds[index] = head.kind;
        seen.lengths[index] = head.len;
    }
    return true;
}

static void check_shape(const fuzz_input *input) {
    const ev_handler *handler = NULL;
    for (uint32_t index = 0; index < changes_module.handler_count; index++) {
        if (changes_module.handlers[index].kind == input->kind) handler = &changes_module.handlers[index];
    }
    changes_fuzz_require(handler != NULL && seen.count <= MODEL_RECORDS);
    for (uint32_t index = 0; index < seen.count; index++) {
        const ev_entry *entry = evcat_entry(&pos_catalog, seen.kinds[index]);
        uint32_t same = 0;
        changes_fuzz_require(entry != NULL);
        changes_fuzz_require(evcat_layout(entry, seen.payloads[index], seen.lengths[index]) == EVCAT_VALID);
        changes_fuzz_require(evcat_values(entry, seen.payloads[index], seen.lengths[index]) == EVCAT_VALID);
        for (uint32_t other = 0; other < seen.count; other++) same += seen.kinds[other] == seen.kinds[index] ? 1u : 0u;
        for (uint32_t emit = 0; emit < handler->emit_count; emit++) {
            if (handler->emits[emit].kind == seen.kinds[index]) changes_fuzz_require(same <= handler->emits[emit].most);
        }
    }
}

static void check_model(void) {
    changes_fuzz_require(seen.count == want.count);
    for (uint32_t index = 0; index < want.count; index++) {
        changes_fuzz_require(seen.kinds[index] == want.records[index].kind && seen.lengths[index] == want.records[index].bytes);
        changes_fuzz_require(memcmp(seen.payloads[index], want.records[index].data, want.records[index].bytes) == 0);
    }
}

static void deliver(const uint8_t *record, bool kit) {
    fuzz_input input;
    changes_fuzz_require(fuzz_delivered(record, payload, &input));
    model_expect(input.kind, payload, &work, &want);
    memset(&seen, 0, sizeof seen);
    if (kit) {
        if (!through_kit(&input)) return;
    } else {
        through_direct(&input);
    }
    check_shape(&input);
    check_model();
    if (kit) {
        memcpy(&work, bench_menu(), sizeof work);
        return;
    }
    for (uint32_t index = 0; index < seen.count; index++) fold(seen.kinds[index], seen.payloads[index], seen.lengths[index]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t records;
    size_t steps;
    const uint8_t *record;
    if (size < FUZZ_HEADER_BYTES) return 0;
    records = data[0] % (FUZZ_RECORDS_MAX + 1u);
    if (records > (size - FUZZ_HEADER_BYTES) / FUZZ_RECORD_BYTES) records = (size - FUZZ_HEADER_BYTES) / FUZZ_RECORD_BYTES;
    steps = (size - FUZZ_HEADER_BYTES) / FUZZ_RECORD_BYTES - records;
    if (steps > FUZZ_INPUTS_MAX) steps = FUZZ_INPUTS_MAX;
    prepare(data[1] % FUZZ_VARIANTS);
    record = data + FUZZ_HEADER_BYTES;
    for (size_t index = 0; index < records; index++, record += FUZZ_RECORD_BYTES) fold_stored(record);
    for (size_t index = 0; index < steps; index++, record += FUZZ_RECORD_BYTES) {
        deliver(record, (data[2] + index * 7u + record[0]) % 16u == 0);
    }
    return 0;
}
