#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/loop/tests/fixture.h"

enum { OPERATIONS_MAX = 40, DRAIN_TURNS = 32, SPACE_LEFT = 100, LOW_TURNS_MOST = 3, DELIVERY_BUDGET = 128 };

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

typedef struct fuzz_model {
    uint32_t budget[FIXTURE_DRIVERS];
    bool started;
    bool first_holds;
    bool stopped;
    int64_t first;
    int64_t latest;
} fuzz_model;

static fuzz_model model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static uint64_t next_wide(fuzz_bytes *bytes) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < 8; index++) value = value << 8 | next_byte(bytes);
    return value;
}

static bool bound(uint16_t system, uint16_t kind, uint8_t driver) {
    for (uint16_t index = 0; index < fx_settings.binding_count; index++) {
        const drv_binding *binding = &fx_settings.bindings[index];
        if (binding->system == system && binding->kind == kind && binding->driver == driver) return true;
    }
    return false;
}

static bool seen_twice(const fake_driver *driver, uint32_t upto) {
    const fake_seen *last = &driver->seen[upto];
    for (uint32_t index = 0; index < upto; index++) {
        const fake_seen *earlier = &driver->seen[index];
        if (!earlier->refused && earlier->system == last->system && earlier->seq == last->seq) return true;
    }
    return false;
}

static void check_drivers(void) {
    require(first_unoffered == 0);
    for (uint8_t number = 0; number < FIXTURE_DRIVERS; number++) {
        const fake_driver *driver = &fake_drivers[number];
        require(driver->seen_count <= FAKE_SEEN);
        for (uint32_t index = 0; index < driver->seen_count; index++) {
            require(bound(driver->seen[index].system, driver->seen[index].kind, number));
            require(driver->seen[index].refused || !seen_twice(driver, index));
        }
    }
}

static void restart(void) {
    check_drivers();
    model.stopped = true;
    (void)simfs_revive(&fx_fs);
    fx_process_died();
    fake_reset();
    fake_drivers[0].offer_first = model.first_holds;
    fake_drivers[1].offer_first = true;
    require(fx_open());
}

static void observe_turn(drvloop_rc code, int64_t started_at, uint64_t steps) {
    require(code == DRVLOOP_OK || code == DRVLOOP_LOW_SPACE || code == DRVLOOP_HOST);
    require(steps <= DRVLOOP_RUN_STEPS + FIXTURE_GROUP_STEPS - 1u);
    require(drvloop_wait_ms(&fx_loop) <= DRVLOOP_WAIT_MAX_MS);
    if (code == DRVLOOP_HOST) {
        restart();
        return;
    }
    require(fx_watch.late == 0);
    require(fx_loop.work_left == (fx_loop.host_rc == EVHOST_OK));
    require(!fx_loop.work_left || drvloop_wait_ms(&fx_loop) == 0);
    require(fx_loop.low_space == (code == DRVLOOP_LOW_SPACE));
    if (!model.started) model.first = started_at;
    if (!model.started || started_at > model.latest) model.latest = started_at;
    model.started = true;
}

static void turn_watched(void) {
    int64_t started_at = (int64_t)fx_mono();
    uint64_t before = step_total;
    drvloop_rc code = watch_turn(0);
    observe_turn(code, started_at, step_total - before);
    if (code == DRVLOOP_HOST) watch_start();
}

static void deliver_extreme(fuzz_bytes *bytes) {
    fixture_note note = {.value = next_byte(bytes)};
    evhost_delivery delivery;
    uint32_t before = fake_drivers[0].seen_count + fake_drivers[1].seen_count;
    bool result;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = (uint16_t)(next_byte(bytes) % 3u == 0 ? next_wide(bytes) : next_byte(bytes) % FIXTURE_SYSTEMS);
    delivery.head.kind = (uint16_t)(next_byte(bytes) % 2u == 0 ? next_wide(bytes) : TOCK_LEFT + next_byte(bytes) % 2u);
    delivery.head.seq = next_byte(bytes) % 2u == 0 ? next_wide(bytes) : next_byte(bytes);
    delivery.head.len = sizeof note;
    delivery.again = (next_byte(bytes) & 1u) != 0;
    delivery.payload = (const unsigned char *)&note;
    result = drvloop_deliver(&fx_loop, &delivery);
    watch_releases();
    if (delivery.system >= EV_MAX_SYSTEMS) require(!result && before == fake_drivers[0].seen_count + fake_drivers[1].seen_count);
}

static void script_push(fuzz_bytes *bytes) {
    static const uint16_t systems[] = {TOCK, CALM, LONE, CALM};
    fake_driver *driver = &fake_drivers[next_byte(bytes) & 1u];
    uint16_t system = systems[next_byte(bytes) & 3u];
    uint32_t act = next_byte(bytes) % (ACT_HIGH + 1u);
    if (act == ACT_REFUSE && (next_byte(bytes) & 3u) != 0) act = ACT_QUIET;
    fake_script(driver, system, act, next_byte(bytes));
}

static void tune_driver(fuzz_bytes *bytes) {
    fake_driver *driver = &fake_drivers[next_byte(bytes) & 1u];
    uint8_t choice = next_byte(bytes);
    driver->busy = (choice & 1u) != 0;
    driver->idle_ms = (uint32_t)next_byte(bytes) * 8u;
    driver->spend_ms = (choice & 2u) != 0 ? next_byte(bytes) : 0u;
    if ((choice & 12u) == 12u) driver->refuse_at = driver->seen_count + 1u + (next_byte(bytes) & 3u);
}

static void step_small(fuzz_bytes *bytes) {
    fx_advance((uint64_t)(next_byte(bytes) % 5u) * 250u);
}

static void step_large(fuzz_bytes *bytes) {
    fx_advance((uint64_t)next_byte(bytes) * 1000u + next_byte(bytes));
}

static void step_back(fuzz_bytes *bytes) {
    fx_rewind((uint64_t)next_byte(bytes) * 40u);
}

static void turn_once(fuzz_bytes *bytes) {
    (void)bytes;
    turn_watched();
}

static uint32_t from_budget(uint8_t number, uint8_t wanted) {
    uint32_t granted = wanted < model.budget[number] ? wanted : model.budget[number];
    model.budget[number] -= granted;
    return granted;
}

static void flood_on(fuzz_bytes *bytes) {
    static const uint16_t systems[] = {TOCK, LONE, CALM, TOCK};
    uint8_t number = next_byte(bytes) & 1u;
    fake_driver *driver = &fake_drivers[number];
    uint8_t choice = next_byte(bytes);
    driver->flood = true;
    driver->flood_capped = true;
    driver->flood_left = from_budget(number, next_byte(bytes));
    driver->flood_system = systems[choice & 3u];
    driver->spin = (choice & 4u) != 0;
    driver->spin_left = from_budget(number, next_byte(bytes));
}

static void spin_on(fuzz_bytes *bytes) {
    uint8_t number = next_byte(bytes) & 1u;
    fake_driver *driver = &fake_drivers[number];
    driver->spin = true;
    driver->spin_left = from_budget(number, next_byte(bytes));
    fake_script(driver, number == 0 ? TOCK : LONE, ACT_LEFT, next_byte(bytes));
}

static void ring_pair(fuzz_bytes *bytes) {
    fake_driver *driver = &fake_drivers[next_byte(bytes) & 1u];
    uint8_t value = next_byte(bytes);
    fake_script(driver, LONE, ACT_LEFT, value);
    fake_script(driver, LONE, ACT_LEFT, (uint64_t)value + 1u);
}

static void low_episode(fuzz_bytes *bytes) {
    uint8_t turns = 1u + next_byte(bytes) % LOW_TURNS_MOST;
    fx_space_left(SPACE_LEFT);
    for (uint8_t turn = 0; turn < turns && !model.stopped; turn++) turn_watched();
    fx_space_back();
}

static void die_soon(fuzz_bytes *bytes) {
    (void)simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1u + next_byte(bytes) % 6u});
}

static void space_low(fuzz_bytes *bytes) {
    (void)bytes;
    fx_space_left(SPACE_LEFT);
}

static void space_back(fuzz_bytes *bytes) {
    (void)bytes;
    fx_space_back();
}

static void (*const OPERATIONS[])(fuzz_bytes *) = {
    step_small, step_large, script_push, turn_once,       turn_once, tune_driver, die_soon, space_low,
    space_back, step_back,  flood_on,    deliver_extreme, spin_on,   low_episode, turn_once, ring_pair,
};

static void operate(fuzz_bytes *bytes) {
    uint8_t operation = next_byte(bytes) % (sizeof OPERATIONS / sizeof OPERATIONS[0]);
    OPERATIONS[operation](bytes);
}

static void calm_drivers(void) {
    for (uint8_t number = 0; number < FIXTURE_DRIVERS; number++) {
        fake_driver *driver = &fake_drivers[number];
        driver->refuse_at = 0;
        driver->spend_ms = 0;
        driver->flood = false;
        driver->spin = false;
    }
}

static void drain(void) {
    fx_space_back();
    (void)simfs_fault(&fx_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0});
    calm_drivers();
    for (uint32_t turn = 0; turn < DRAIN_TURNS && !model.stopped; turn++) {
        turn_watched();
        if (!model.stopped && ticks_settled()) return;
    }
    require(model.stopped);
}

static void check_seconds(void) {
    uint64_t expected;
    if (model.stopped || !model.started) return;
    require(ticks_settled());
    expected = (uint64_t)(model.latest - model.first) / 1000u + 1u;
    require(fixture_tock.seconds == expected);
    require(fixture_echo.seconds == expected);
    require(fixture_lone.seconds == expected);
    require(fixture_tock.bad_ticks == 0 && fixture_echo.bad_ticks == 0 && fixture_lone.bad_ticks == 0);
    require(fixture_calm.inputs == fixture_calm.asks);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    memset(&model, 0, sizeof model);
    for (uint8_t number = 0; number < FIXTURE_DRIVERS; number++) model.budget[number] = DELIVERY_BUDGET;
    loop_fx_reset();
    model.first_holds = (next_byte(&bytes) & 1u) != 0;
    fake_drivers[0].offer_first = model.first_holds;
    fake_drivers[1].offer_first = true;
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = ECHO, .kind = ECHO_TICK};
    fx_settings.ticks[fx_settings.tick_count++] = (drv_tick){.system = LONE, .kind = LONE_TICK};
    fx_ring_to(1);
    fx_settings.check_states = false;
    require(fx_open());
    watch_start();
    for (uint32_t index = 0; index < OPERATIONS_MAX && bytes.position < bytes.size; index++) operate(&bytes);
    drain();
    check_drivers();
    check_seconds();
    return 0;
}
