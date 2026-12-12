#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/venue/reservations/resv/tests/resv_bench.h"
#include "systems/venue/reservations/resv/src/resv_part.h"

enum {
    AREA_BYTES = 65536,
    STEP_BYTES = 16384,
    JOURNAL_BYTES = 4194304,
    PAYLOAD_BYTES = 2048,
    MICROSECONDS = 1000000,
    DEFAULT_ARRIVAL = 1290
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char payload_buffer[PAYLOAD_BYTES];
static resv_state state;
static evtest_kit kit;
static uint16_t refused_kind;

static void refuser_on_record(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)payload;
    if (refused_kind != 0 && head->kind == refused_kind) (void)ev_reserve(out, RESERVATIONS_ANSWERED, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = RESERVATIONS_FAILED, .least = sizeof(reservations_outcome), .entry = &reservations_failed_entry,
     .handle = refuser_on_record},
    {.kind = RESERVATIONS_SET, .least = sizeof(reservations_core), .entry = &reservations_set_entry,
     .handle = refuser_on_record},
};

static const ev_module refuser_module = {.name = "reservations.refuser", .handlers = refuser_handlers, .handler_count = 2};

static const ev_instance instances[] = {
    {.module = &resv_module, .state = &state, .state_bytes = sizeof state},
    {.module = &refuser_module},
};

static const ev_subsystem subsystem = {
    .name = "reservations", .catalog = &reservations_catalog, .instances = instances, .instance_count = 2};

static const ev_subsystem alone = {
    .name = "reservations", .catalog = &reservations_catalog, .instances = instances, .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {RESERVATIONS_PUT, &reservations_put_entry},   {RESERVATIONS_PUT_CANCELLED, &reservations_put_cancelled_entry},
    {RESERVATIONS_DROP, &reservations_drop_entry}, {RESERVATIONS_APPLY, &reservations_apply_entry},
    {RESERVATIONS_FAIL, &reservations_fail_entry}, {RESERVATIONS_CLOCK_TICK, &clock_tick_entry},
};

static bool waiting_incomplete(const resv_book *book) {
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state == RESV_ENTRY_WAITING && !resv_texts_complete(book, entry)) return true;
    }
    return false;
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const resv_book *book = evtest_state(bench, "reservations.book", NULL);
    evtest_need need = {.seconds = 0, .data_time = false};
    (void)context;
    (void)time_known;
    if (book != NULL && waiting_incomplete(book)) need.seconds = 1;
    return need;
}

static const uint16_t cross_kinds[] = {RESERVATIONS_REQUESTED};

static const evtest_need_config need_config = {
    .need = bench_need, .wake_selector = "reservations.book", .wake_offset = offsetof(resv_book, wake_s),
    .tick_kind = RESERVATIONS_CLOCK_TICK, .wake_kind = RESERVATIONS_CLOCK_WAKE, .cross_kinds = cross_kinds,
    .cross_count = sizeof cross_kinds / sizeof cross_kinds[0]};

static bool judged = true;

void resv_bench_judge(bool enabled) {
    judged = enabled;
}

uint32_t resv_bench_need(void) {
    return waiting_incomplete(resv_bench_book()) ? 1u : 0u;
}

static bool open_with(const ev_subsystem *wired) {
    evtest_config config = {.system_name = "venue", .subsystem = wired, .module = "reservations.resv",
                            .area = area, .area_bytes = sizeof area, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0],
                               .need = judged ? &need_config : NULL};
    refused_kind = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool resv_bench_open(void) {
    return open_with(&subsystem);
}

bool resv_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = open_with(&alone);
        return opened;
    }
    refused_kind = 0;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

void bench_refuse_on(uint16_t kind) {
    refused_kind = kind;
}

evtest_kit *resv_bench_kit(void) {
    return &kit;
}

const resv_book *resv_bench_book(void) {
    return &state.book;
}

int64_t bench_time_us(int64_t seconds) {
    return seconds * MICROSECONDS;
}

evtest_rc resv_bench_step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_step(&kit, &event);
}

uint32_t bench_send(uint16_t kind, const void *payload, uint32_t length) {
    if (resv_bench_step_at(kind, payload, length, bench_time_us(BENCH_NOW)) != EVTEST_OK) return 1000;
    return evtest_output_count(&kit.bench);
}

evtest_rc bench_fold_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = false};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc bench_fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_time_us(BENCH_NOW),
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc bench_wake_after(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_outputs(&kit);
}

bool resv_bench_refold(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

uint32_t resv_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

static const unsigned char *output_of(uint32_t index, ev_head *head) {
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, head, &payload)) return NULL;
    return payload;
}

uint16_t resv_bench_kind(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? EV_NO_KIND : head.kind;
}

uint32_t bench_output_bytes(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? 0 : head.len;
}

reservations_rejected resv_bench_rejected(uint32_t index) {
    ev_head head;
    reservations_rejected rejected;
    const unsigned char *payload = output_of(index, &head);
    memset(&rejected, 0xEE, sizeof rejected);
    if (payload != NULL && head.kind == RESERVATIONS_REJECTED) memcpy(&rejected, payload, sizeof rejected);
    return rejected;
}

uint8_t resv_bench_reason(uint32_t index) {
    if (resv_bench_kind(index) != RESERVATIONS_REJECTED) return BENCH_NO_OUTPUT;
    return resv_bench_rejected(index).reason;
}

reservations_outcome bench_outcome(uint32_t index) {
    ev_head head;
    reservations_outcome outcome;
    const unsigned char *payload = output_of(index, &head);
    bool fits = payload != NULL && (head.kind == RESERVATIONS_APPLIED || head.kind == RESERVATIONS_FAILED);
    memset(&outcome, 0xEE, sizeof outcome);
    if (fits) memcpy(&outcome, payload, sizeof outcome);
    return outcome;
}

reservations_outside bench_outside(uint32_t index) {
    ev_head head;
    reservations_outside outside;
    const unsigned char *payload = output_of(index, &head);
    memset(&outside, 0xEE, sizeof outside);
    if (payload != NULL && head.kind == RESERVATIONS_CHANGED_OUTSIDE) memcpy(&outside, payload, sizeof outside);
    return outside;
}

void bench_id(uint8_t identity[16], unsigned number) {
    static const uint8_t base[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                     0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x00, 0x00};
    memcpy(identity, base, sizeof base);
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void bench_event_id(uint8_t identity[16], unsigned number) {
    memset(identity, 0, 16);
    identity[0] = 0x6f;
    identity[6] = 0x4c;
    identity[8] = 0x8e;
    identity[15] = (uint8_t)number;
}

void resv_bench_table(char table[16], const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    memset(table, 0, 16);
    if (length > 0) memcpy(table, text, length < 16 ? length : 16);
}

reservations_core resv_bench_core(uint32_t resv, uint32_t event, const char *table, uint8_t party) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    bench_id(core.reservation, resv);
    bench_event_id(core.event, event);
    resv_bench_table(core.table, table);
    core.created_utc = BENCH_NOW - 7200;
    core.updated_utc = BENCH_NOW - 3600;
    core.arrival_min = DEFAULT_ARRIVAL;
    core.party = party;
    core.status = RESERVATIONS_STATUS_ACTIVE;
    core.lang[0] = 'e';
    core.lang[1] = 'n';
    return core;
}

static uint32_t place_texts(unsigned char *tail, uint16_t *lengths[RESV_TEXT_FIELDS], const bench_texts *texts) {
    uint32_t used = 0;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        const char *text = texts == NULL ? NULL : texts->text[field];
        size_t length = text == NULL ? 0 : strlen(text);
        if (used + length > PAYLOAD_BYTES - 256) length = 0;
        *lengths[field] = (uint16_t)length;
        if (length > 0) memcpy(tail + used, text, length);
        used += (uint32_t)length;
    }
    return used;
}

static uint32_t core_payload(const reservations_core *core, const bench_texts *texts) {
    reservations_core made = *core;
    uint16_t *lengths[RESV_TEXT_FIELDS] = {&made.name_bytes, &made.phone_bytes, &made.email_bytes, &made.notes_bytes,
                                           &made.reason_bytes};
    uint32_t used = place_texts(payload_buffer + sizeof made, lengths, texts);
    memcpy(payload_buffer, &made, sizeof made);
    return (uint32_t)sizeof made + used;
}

uint32_t resv_bench_put(const reservations_core *core, const bench_texts *texts) {
    return bench_send(RESERVATIONS_PUT, payload_buffer, core_payload(core, texts));
}

static uint8_t texts_bits(const bench_texts *texts) {
    uint8_t bits = 0;
    for (size_t field = 0; texts != NULL && field < RESV_TEXT_FIELDS; field++) {
        const char *text = texts->text[field];
        if (text != NULL && text[0] != '\0') bits |= (uint8_t)(1u << field);
    }
    return bits;
}

uint32_t bench_put_row(const reservations_core *core, const bench_texts *texts) {
    reservations_core made = *core;
    made.texts = texts_bits(texts);
    return resv_bench_put(&made, texts);
}

uint32_t bench_seed_row(unsigned resv, unsigned event, const char *table) {
    reservations_core core = resv_bench_core(resv, event, table, 4);
    bench_texts texts = {{"Mira Example", "+000 000 0101", "mira@example.com", NULL, NULL}};
    return bench_put_row(&core, &texts);
}

evtest_rc bench_fold_set(const reservations_core *core, const bench_texts *texts) {
    return bench_fold_stored(RESERVATIONS_SET, payload_buffer, core_payload(core, texts));
}
