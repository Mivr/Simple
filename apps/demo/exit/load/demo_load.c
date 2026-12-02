#include "apps/demo/exit/load/demo_load.h"

#include <string.h>

#include "apps/demo/app/demo_app.h"

enum { LOAD_BATCH = 64 };

void demo_load_random(simrng_t *rng, uint32_t request, demo_load_ask *ask) {
    memset(ask, 0, sizeof *ask);
    ask->request = request;
    ask->counter = (uint32_t)(1u + simrng_below(rng, DEMO_LOAD_COUNTERS));
    ask->amount = (int32_t)simrng_below(rng, 2u * DEMO_LOAD_AMOUNT_SPAN + 1u) - DEMO_LOAD_AMOUNT_SPAN;
    ask->label_bytes = (uint16_t)simrng_below(rng, DESK_LABEL_MAX + 1u);
    for (uint16_t index = 0; index < ask->label_bytes; index++) {
        ask->label[index] = (char)('a' + simrng_below(rng, 26u));
    }
}

uint32_t demo_load_payload(const demo_load_ask *ask, unsigned char *payload, uint32_t cap) {
    desk_ask fixed = {.request = ask->request, .counter = ask->counter, .amount = ask->amount,
                      .label_bytes = ask->label_bytes, .reserved = {0, 0}};
    uint32_t label = ask->label_bytes > DESK_LABEL_MAX ? DESK_LABEL_MAX : ask->label_bytes;
    uint32_t len = (uint32_t)sizeof fixed + label;
    if (cap < len) return 0;
    memset(payload, 0, cap);
    memcpy(payload, &fixed, sizeof fixed);
    memcpy(payload + sizeof fixed, ask->label, label);
    return len;
}

evhost_rc demo_load_push(evhost *host, const demo_load_ask *ask) {
    _Alignas(8) unsigned char payload[DEMO_LOAD_PAYLOAD_BYTES];
    evhost_input input = {.system = DEMO_KIOSK, .kind = DESK_ASK, .len = 0, .payload = payload};
    input.len = demo_load_payload(ask, payload, sizeof payload);
    return evhost_push(host, &input);
}

evhost_rc demo_load_drain(evhost *host, demo_load_tally *tally) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t round = 0; result == EVHOST_OK && round < DEMO_LOAD_ROUNDS; round++) {
        evhost_ran ran;
        result = evhost_run(host, &ran);
        if (result != EVHOST_OK) break;
        tally->groups++;
        tally->steps += ran.steps;
        tally->records += ran.records;
        tally->bytes += ran.bytes;
    }
    tally->result = result;
    return result;
}

bool demo_load_run(evhost *host, const demo_load_plan *plan, demo_load_tally *tally) {
    simrng_t rng;
    uint32_t requests = plan->requests == 0 || plan->requests > DEMO_LOAD_REQUESTS ? DEMO_LOAD_REQUESTS : plan->requests;
    simrng_seed(&rng, plan->seed);
    for (uint32_t index = 0; index < plan->asks; index++) {
        demo_load_ask ask;
        demo_load_random(&rng, index % requests, &ask);
        if (ask.counter == plan->avoid_counter) ask.counter = 1;
        if (demo_load_push(host, &ask) != EVHOST_OK) return false;
        tally->pushed++;
        if (tally->pushed % LOAD_BATCH == 0 && demo_load_drain(host, tally) != EVHOST_IDLE) return false;
    }
    return demo_load_drain(host, tally) == EVHOST_IDLE;
}

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    demo_load_room *room = context;
    (void)key;
    if (deadline != EVHOST_LOCK_DEADLINE) return PORTS_LOCK_E_ERROR;
    if (room->held) return PORTS_LOCK_E_HELD;
    room->held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    demo_load_room *room = context;
    if (!room->held) return PORTS_LOCK_E_NOT_HELD;
    room->held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const demo_load_room *room = context;
    return room->held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};
static const char FILE_NAME[] = "events";
static const char LOCK_KEY[] = "events.lock";

static bool drop_delivery(void *context, const evhost_delivery *delivery) {
    (void)context;
    return delivery != NULL;
}

core_str_t demo_load_file_name(void) {
    return (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
}

static void room_reset(demo_load_room *room) {
    simrng_seed(&room->random, DEMO_LOAD_FILE_SEED);
    room->guard.poisoned = false;
    room->held = false;
}

static void config_room(evhost_config *config, demo_load_room *room) {
    config->lock = (ports_lock_t){.ops = &lock_ops, .ctx = room};
    config->random = simrng_port(&room->random);
    config->guard = &room->guard;
    config->tables = (evplan_tables){room->kinds, DEMO_LOAD_KINDS, room->refs, DEMO_LOAD_REFS, room->instances,
                                     DEMO_LOAD_INSTANCES};
    config->memory = (evhost_memory){.bytes = room->memory, .size = sizeof room->memory};
    config->scratch = room->scratch;
    config->scratch_bytes = sizeof room->scratch;
}

static void config_limits(evhost_config *config) {
    config->group_bytes = DEMO_LOAD_GROUP_BYTES;
    config->window_bytes = DEMO_LOAD_WINDOW_BYTES;
    config->block_bytes = DEMO_LOAD_BLOCK_BYTES;
    config->group_steps = DEMO_LOAD_GROUP_STEPS;
    config->refusal_limit = DEMO_LOAD_REFUSAL_LIMIT;
    config->reserve_bytes = DEMO_LOAD_RESERVE_BYTES;
}

evhost_config demo_load_config(demo_load_room *room, const ev_application *application, ports_kfs_t files,
                               ports_wall_t wall) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    room_reset(room);
    config.application = application;
    config.files = files;
    config.file_name = demo_load_file_name();
    config.lock_key = (core_str_t){.ptr = LOCK_KEY, .len = sizeof LOCK_KEY - 1u};
    config.wall = wall;
    config.outlet = (evhost_outlet){.context = NULL, .deliver = drop_delivery};
    config_room(&config, room);
    config_limits(&config);
    return config;
}
