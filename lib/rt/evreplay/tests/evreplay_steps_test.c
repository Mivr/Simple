#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { PAYLOAD_AT = 48, TOTAL_AT = PAYLOAD_AT + 8, TIME_AT = 40 };

typedef struct turn_store {
    unsigned char buffers[EVSTEP_BLOB_WINDOWS][KIT_BLOB_BYTES];
    uint32_t next;
    uint32_t calls;
} turn_store;

static evreplay_report report;
static kit_model model;
static turn_store turns;

static const unsigned char *turn_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    turn_store *store = context;
    unsigned char *buffer = store->buffers[store->next % EVSTEP_BLOB_WINDOWS];
    store->next++;
    store->calls++;
    for (uint32_t index = 0; index < KIT_BLOB_BYTES; index++) buffer[index] = (unsigned char)(hash[0] * 3u + index);
    *bytes = KIT_BLOB_BYTES;
    return buffer;
}

static void reader_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    desk_ask ask;
    desk_reply reply;
    const unsigned char *window[EVSTEP_BLOB_WINDOWS] = {NULL, NULL};
    uint32_t bytes[EVSTEP_BLOB_WINDOWS] = {0, 0};
    uint32_t length = 0;
    unsigned char *place;
    memcpy(&ask, payload, sizeof ask);
    (void)head;
    for (uint32_t index = 0; index < ask.mode; index++) {
        const unsigned char *got = ev_view_blob(view, payload + index * 8u, &length);
        if (index >= EVSTEP_BLOB_WINDOWS) continue;
        window[index] = got;
        bytes[index] = length;
    }
    reply = (desk_reply){ask.key, app_blob_total(window[0], bytes[0]) + app_blob_total(window[1], bytes[1])};
    place = ev_reserve(out, DESK_REPLY, sizeof reply);
    if (place == NULL) return;
    memcpy(place, &reply, sizeof reply);
    ev_commit(out);
}

static const ev_entry *const reader_entries[] = {&evreplay_desk_ask_entry, &evreplay_desk_reply_entry};

static const ev_catalog reader_catalog = {.name = "front.desk", .scope = 1, .entries = reader_entries,
                                          .entry_count = 2};

static const ev_emit reader_emits[] = {{.kind = DESK_REPLY, .most = 1, .entry = &evreplay_desk_reply_entry}};

static const ev_handler reader_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evreplay_desk_ask_entry, .handle = reader_on_ask,
     .emits = reader_emits, .emit_count = 1},
};

static const ev_module reader_module = {.name = "desk.reader", .handlers = reader_handlers, .handler_count = 1};

static const ev_instance reader_instances[] = {{.module = &reader_module}};

static const ev_subsystem reader_subsystems[] = {
    {.name = "desk", .catalog = &reader_catalog, .instances = reader_instances, .instance_count = 1},
};

static const ev_kind_ref reader_inputs[] = {{.kind = DESK_ASK, .entry = &evreplay_desk_ask_entry}};

static const ev_kind_ref reader_outlets[] = {{.kind = DESK_REPLY, .entry = &evreplay_desk_reply_entry}};

static const ev_system reader_system = {.name = "front", .subsystems = reader_subsystems, .subsystem_count = 1,
                                        .inputs = reader_inputs, .input_count = 1, .outlets = reader_outlets,
                                        .outlet_count = 1, .step_bytes = APP_STEP_BYTES, .inbox_bytes = 4096,
                                        .inbox_inputs = 8};

static const ev_system *const reader_systems[] = {&reader_system};

static const ev_application reader_application = {.name = "replay", .systems = reader_systems, .system_count = 1};

static bool run_asks(host_setup *setup, const kit_ask *asks, uint32_t count) {
    uint32_t index;
    if (!replay_kit_start() || !host_open(setup)) return false;
    for (index = 0; index < count; index++) {
        if (!host_push(&asks[index])) return false;
    }
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static int64_t stored_time(rawfile_type type, uint16_t system, uint16_t kind, uint32_t nth) {
    rawfile_record record;
    if (!kit_find_record((kit_wanted){type, system, kind, nth}, &record)) return 0;
    return record.head.time_us;
}

static void t_refused_steps_replay_the_same(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    evreplay_config config = evreplay_kit_config(&replay_app);
    static kit_ask asks[5];
    asks[0] = kit_ask_of(1, 10, ASK_REFUSE);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    asks[2] = kit_ask_of(3, 30, ASK_REFUSE_THERE);
    asks[3] = kit_ask_of(4, 40, ASK_FORWARD);
    asks[4] = kit_ask_of(5, 50, ASK_REFUSE);
    CHECK(test, run_asks(&setup, asks, 5));
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK(test, kit_model_fold(&model));
    CHECK_EQ_U64(test, model.book.refused, 3);
    CHECK_EQ_U64(test, model.totals.refused, 1);
    CHECK_EQ_U64(test, model.book.asks, 5);
    CHECK(test, evreplay_kit_states_match(&model));
}

static bool refused_then_forwarded(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask asks[2];
    asks[0] = kit_ask_of(1, 10, ASK_REFUSE);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    return run_asks(&setup, asks, 2);
}

static uint64_t front_add_serial(void) {
    rawfile_record add;
    count_add fixed;
    if (!kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, FRONT_ADD, 0}, &add)) return 0;
    memcpy(&fixed, add.payload, sizeof fixed);
    return fixed.serial;
}

static evreplay_rc replay_of_the_app(void) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    return replay_kit_replay(&config, &report);
}

static void t_refold_after_a_refusal_rebuilds_state(ctest_t *test) {
    CHECK(test, refused_then_forwarded());
    CHECK_EQ_U64(test, front_add_serial(), 1);
    CHECK_EQ_I64(test, replay_of_the_app(), EVREPLAY_SAME);
}

static void t_stamps_going_back_in_time_replay_the_same(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    evreplay_config config = evreplay_kit_config(&replay_app);
    static kit_ask asks[4];
    asks[0] = kit_ask_of(1, 10, ASK_FORWARD);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    asks[2] = kit_ask_of(3, 30, ASK_FORWARD);
    asks[3] = kit_ask_of(4, 40, ASK_FORWARD);
    setup.clock_step = -7000;
    CHECK(test, run_asks(&setup, asks, 4));
    CHECK(test, stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 1) < stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0));
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, evreplay_kit_states_match(&model));
    setup.time_unknown = true;
    CHECK(test, run_asks(&setup, asks, 4));
    CHECK_EQ_I64(test, stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0), INT64_MIN);
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
}

static void t_routed_step_carries_the_origin_stamp_and_replays(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    evreplay_config config = evreplay_kit_config(&replay_app);
    kit_ask asks[1];
    asks[0] = kit_ask_of(1, 10, ASK_FORWARD);
    setup.clock_step = 100000;
    CHECK(test, run_asks(&setup, asks, 1));
    CHECK_EQ_I64(test, stored_time(RAWFILE_RECEIVED, TALLY + 1u, COUNT_ADD, 0),
                 stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0));
    CHECK_EQ_I64(test, stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_REPLY, 0),
                 stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0));
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
}

static bool blob_file(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask asks[3];
    uint32_t index;
    for (index = 0; index < KIT_BLOB_BYTES; index++) kit_blob_bytes()[index] = (unsigned char)(index * 7u + 3u);
    asks[0] = kit_blob_ask(1);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    asks[2] = kit_blob_ask(3);
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    return run_asks(&setup, asks, 3);
}

static void check_blob_replays(ctest_t *test, uint64_t reply_offset) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    config.blobs = kit_blob_window;
    config.blob_context = kit_blob_bytes();
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    kit_blob_bytes()[0] ^= 0x01;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.offset, reply_offset);
    CHECK_EQ_U64(test, report.byte, TOTAL_AT);
    kit_blob_bytes()[0] ^= 0x01;
    config.blobs = NULL;
    config.blob_context = NULL;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.offset, reply_offset);
}

static void t_step_that_read_a_blob_replays_the_same_with_the_same_window(ctest_t *test) {
    rawfile_record reply;
    desk_reply fixed;
    CHECK(test, blob_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_REPLY, 0}, &reply));
    memcpy(&fixed, reply.payload, sizeof fixed);
    CHECK_EQ_I64(test, fixed.total, app_blob_total(kit_blob_bytes(), KIT_BLOB_BYTES));
    check_blob_replays(test, reply.offset);
}

static kit_ask reader_ask(uint8_t key, uint8_t amount, uint16_t reads) {
    kit_ask ask = kit_ask_of(key, amount, reads);
    ask.note_bytes = NOTE_MAX;
    for (uint32_t index = 0; index < NOTE_MAX; index++) ask.note[index] = (unsigned char)(key + amount + index);
    return ask;
}

static int64_t window_total(uint8_t seed) {
    unsigned char content[KIT_BLOB_BYTES];
    for (uint32_t index = 0; index < KIT_BLOB_BYTES; index++) content[index] = (unsigned char)(seed * 3u + index);
    return app_blob_total(content, KIT_BLOB_BYTES);
}

static int64_t reply_total(uint32_t nth) {
    rawfile_record record;
    desk_reply fixed = {0, INT64_MIN};
    if (kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_REPLY, nth}, &record)) {
        memcpy(&fixed, record.payload, sizeof fixed);
    }
    return fixed.total;
}

static void check_refusal(ctest_t *test) {
    rawfile_record record;
    rawfile_record refused_ask;
    ev_step_refused refusal;
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, EV_KIND_STEP_REFUSED, 0}, &record));
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 1}, &refused_ask));
    memcpy(&refusal, record.payload, sizeof refusal);
    CHECK_EQ_I64(test, refusal.reason, EV_REFUSED_BLOB_WINDOWS);
    CHECK_EQ_U64(test, refusal.module, 0);
    CHECK_EQ_U64(test, refusal.kind, DESK_ASK);
    CHECK_EQ_U64(test, refusal.emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, refusal.at_seq, refused_ask.head.seq);
}

static bool reader_file(void) {
    host_setup setup = kit_setup(&reader_application);
    static kit_ask asks[3];
    asks[0] = reader_ask(1, 2, 2);
    asks[1] = reader_ask(3, 4, 3);
    asks[2] = reader_ask(5, 6, 2);
    memset(&turns, 0, sizeof turns);
    setup.blobs = turn_blob;
    setup.blob_context = &turns;
    return run_asks(&setup, asks, 3);
}

static void t_replay_refuses_a_third_window_as_the_host_did(ctest_t *test) {
    static evreplay_config config;
    CHECK(test, reader_file());
    CHECK_EQ_U64(test, turns.calls, 6);
    CHECK_EQ_I64(test, reply_total(0), window_total(1) + window_total(2));
    CHECK_EQ_I64(test, reply_total(1), window_total(5) + window_total(6));
    CHECK_EQ_I64(test, reply_total(2), INT64_MIN);
    check_refusal(test);
    config = evreplay_kit_config(&reader_application);
    config.blobs = turn_blob;
    config.blob_context = &turns;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, turns.calls, 12);
    config.blobs = NULL;
    config.blob_context = NULL;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_DIFFERENT);
}

CTEST_SUITE("evreplay_steps", {"refused_steps_replay_the_same", t_refused_steps_replay_the_same},
            {"refold_after_a_refusal_rebuilds_state", t_refold_after_a_refusal_rebuilds_state},
            {"stamps_going_back_in_time_replay_the_same", t_stamps_going_back_in_time_replay_the_same},
            {"routed_step_carries_the_origin_stamp_and_replays", t_routed_step_carries_the_origin_stamp_and_replays},
            {"step_that_read_a_blob_replays_the_same_with_the_same_window",
             t_step_that_read_a_blob_replays_the_same_with_the_same_window},
            {"replay_refuses_a_third_window_as_the_host_did", t_replay_refuses_a_third_window_as_the_host_did})
