#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_kit.h"

static evreplay replay;
static rawfile_guard guard;
static _Alignas(8) unsigned char memory[KIT_MEMORY_BYTES];
static _Alignas(8) evplan_kind kinds[KIT_KINDS];
static _Alignas(8) evplan_ref refs[KIT_REFS];
static _Alignas(8) evplan_instance instances[KIT_INSTANCES];
static unsigned char blob[KIT_BLOB_BYTES];

static const unsigned char blob_hash[EV_BLOB_HASH_BYTES] = {
    0x31, 0x42, 0x53, 0x64, 0x75, 0x86, 0x97, 0xA8, 0xB9, 0xCA, 0xDB, 0xEC, 0xFD, 0x0E, 0x1F, 0x20,
    0x32, 0x43, 0x54, 0x65, 0x76, 0x87, 0x98, 0xA9, 0xBA, 0xCB, 0xDC, 0xED, 0xFE, 0x0F, 0x10, 0x21};

evreplay_config evreplay_kit_config(const ev_application *application) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    guard.poisoned = false;
    config.application = application;
    config.files = kit_port();
    config.file_name = evreplay_kit_name();
    config.guard = &guard;
    config.tables = (evplan_tables){kinds, KIT_KINDS, refs, KIT_REFS, instances, KIT_INSTANCES};
    config.memory = memory;
    config.memory_bytes = sizeof memory;
    config.group_bytes = KIT_GROUP_BYTES;
    config.window_bytes = KIT_WINDOW_BYTES;
    return config;
}

evreplay_rc replay_kit_replay(const evreplay_config *config, evreplay_report *report) {
    return evreplay_run(&replay, config, report);
}

evreplay *kit_replayed(void) {
    return &replay;
}

unsigned char *kit_memory(void) {
    return memory;
}

rawfile_guard *evreplay_kit_guard(void) {
    return &guard;
}

kit_ask kit_ask_of(uint64_t key, int32_t amount, uint16_t mode) {
    kit_ask ask;
    memset(&ask, 0, sizeof ask);
    ask.key = key;
    ask.amount = amount;
    ask.mode = mode;
    ask.note_bytes = (uint16_t)(key % 5u);
    memset(ask.note, 'n', ask.note_bytes);
    return ask;
}

const unsigned char *kit_blob_hash(void) {
    return blob_hash;
}

kit_ask kit_blob_ask(uint64_t key) {
    kit_ask ask = kit_ask_of(key, 0, ASK_BLOB);
    ask.note_bytes = EV_BLOB_HASH_BYTES;
    memcpy(ask.note, blob_hash, EV_BLOB_HASH_BYTES);
    return ask;
}

unsigned char *kit_blob_bytes(void) {
    return blob;
}

const unsigned char *kit_blob_window(void *context, const unsigned char *hash, uint32_t *bytes) {
    *bytes = 0;
    if (context == NULL || memcmp(hash, blob_hash, EV_BLOB_HASH_BYTES) != 0) return NULL;
    *bytes = KIT_BLOB_BYTES;
    return context;
}

static void model_front_values(desk_book *book, const rawfile_record *record) {
    desk_ask ask;
    desk_reply reply;
    ev_started started;
    if (record->head.kind == DESK_ASK) {
        memcpy(&ask, record->payload, sizeof ask);
        book->amount += ask.amount;
        book->asks++;
    }
    if (record->head.kind == DESK_REPLY) {
        memcpy(&reply, record->payload, sizeof reply);
        book->totals += reply.total;
        book->replies++;
    }
    if (record->head.kind == EV_KIND_STARTED) {
        memcpy(&started, record->payload, sizeof started);
        book->starts = started.starts;
    }
}

static void model_front(kit_model *model, const rawfile_record *record) {
    desk_book *book = &model->book;
    uint16_t kind = record->head.kind;
    model_front_values(book, record);
    if (kind == FRONT_ADDED) book->added++;
    if (kind == FRONT_MARK) book->marks++;
    if (kind == EV_KIND_STEP_REFUSED) book->refused++;
}

static void model_tally(kit_model *model, const rawfile_record *record) {
    count_add add;
    count_totals *totals = &model->totals;
    uint16_t kind = record->head.kind;
    if (kind == COUNT_ADD) {
        memcpy(&add, record->payload, sizeof add);
        totals->sums[add.key % SUM_SLOTS] += add.amount;
    }
    if (kind == COUNT_ADDED) totals->added++;
    if (kind == TALLY_MARK) totals->marks++;
    if (kind == EV_KIND_STEP_REFUSED) totals->refused++;
    if (kind == EV_KIND_STARTED) totals->starts++;
}

static bool model_visit(void *context, const rawfile_record *record) {
    kit_model *model = context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->system < 1 || record->system > 2) return false;
    model->next_seq[record->system - 1u] = record->head.seq + 1u;
    if (record->system == FRONT + 1u) model_front(model, record);
    if (record->system == TALLY + 1u) model_tally(model, record);
    return true;
}

bool kit_model_fold(kit_model *model) {
    static rawfile file;
    static _Alignas(8) unsigned char buffer[KIT_SLOT_BYTES];
    rawfile_guard fresh = {false};
    rawfile_open_args args;
    rawfile_opened opened;
    memset(model, 0, sizeof *model);
    model->next_seq[0] = 1;
    model->next_seq[1] = 1;
    memset(&args, 0, sizeof args);
    args.files = kit_port();
    args.name = evreplay_kit_name();
    args.guard = &fresh;
    args.read_only = true;
    args.buffer = buffer;
    args.buffer_bytes = sizeof buffer;
    args.visit = model_visit;
    args.context = model;
    return rawfile_open(&file, &args, &opened) == RAWFILE_OK;
}

static bool state_equals(uint16_t system, const char *name, const void *expected, uint32_t bytes) {
    uint32_t size = 0;
    const void *state = evreplay_state(&replay, system, evreplay_selector(&replay, system, name), &size);
    return state != NULL && size == bytes && memcmp(state, expected, bytes) == 0;
}

bool evreplay_kit_states_match(const kit_model *model) {
    if (!state_equals(FRONT, "desk.book", &model->book, sizeof model->book)) return false;
    if (!state_equals(TALLY, "count.totals", &model->totals, sizeof model->totals)) return false;
    if (evreplay_next_seq(&replay, FRONT) != model->next_seq[0]) return false;
    return evreplay_next_seq(&replay, TALLY) == model->next_seq[1];
}

static bool push_asks(void) {
    static const int32_t amounts[] = {120, -40, 75, 300, 9, -2, 61};
    static const uint16_t modes[] = {ASK_FORWARD, ASK_FORWARD, ASK_REFUSE, ASK_FORWARD, ASK_REFUSE_THERE,
                                     ASK_FORWARD, ASK_FORWARD};
    uint32_t index;
    for (index = 0; index < sizeof amounts / sizeof amounts[0]; index++) {
        kit_ask ask = kit_ask_of(100u + index, amounts[index], modes[index]);
        if (!host_push(&ask)) return false;
    }
    return true;
}

bool kit_clean_file(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask late = kit_ask_of(900, 33, ASK_FORWARD);
    if (!replay_kit_start() || !host_open(&setup) || !push_asks() || !host_run_idle()) return false;
    host_close();
    if (!host_open(&setup) || !host_push(&late) || !host_run_idle()) return false;
    host_close();
    return true;
}
