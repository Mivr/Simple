#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/tests/fixture.h"

fake_driver fake_drivers[FIXTURE_DRIVERS];
uint8_t turn_log[TURN_LOG];
uint32_t turn_log_count;
uint8_t take_log[TURN_LOG];
uint8_t take_held_log[TURN_LOG];
uint32_t first_unoffered;
uint32_t take_log_count;
void (*fake_turn_hook)(void);

enum { UNKNOWN_BASE = 1000000 };

void fake_reset(void) {
    memset(fake_drivers, 0, sizeof fake_drivers);
    memset(turn_log, 0, sizeof turn_log);
    turn_log_count = 0;
    memset(take_log, 0, sizeof take_log);
    memset(take_held_log, 0, sizeof take_held_log);
    first_unoffered = 0;
    take_log_count = 0;
    fake_turn_hook = NULL;
    for (uint8_t index = 0; index < FIXTURE_DRIVERS; index++) {
        fake_driver *driver = &fake_drivers[index];
        driver->number = index;
        driver->idle_ms = DRVLOOP_WAIT_MAX_MS;
        driver->inlet.bytes = driver->hold_bytes;
        driver->inlet.capacity = FAKE_HOLD_BYTES;
    }
}

static void remember(fake_driver *driver, const evhost_delivery *delivery) {
    fake_seen *seen = &driver->seen[driver->seen_count % FAKE_SEEN];
    fixture_note note = {.value = 0};
    if (delivery->head.kind != EV_KIND_STEP_REFUSED && delivery->head.len >= sizeof note)
        memcpy(&note, delivery->payload, sizeof note);
    seen->system = delivery->system;
    seen->kind = delivery->head.kind;
    seen->again = delivery->again;
    seen->seq = delivery->head.seq;
    seen->value = note.value;
    seen->refused = false;
    driver->seen_count++;
}

static bool spins_on(const evhost_delivery *delivery) {
    if (delivery->again) return false;
    if (delivery->system == TOCK) return delivery->head.kind == TOCK_LEFT;
    return delivery->system == LONE && delivery->head.kind == LONE_RING;
}

static void spin_again(fake_driver *driver, const evhost_delivery *delivery) {
    fixture_ask ask;
    evhost_input input;
    if (!driver->spin || driver->spin_left == 0 || !spins_on(delivery)) return;
    driver->last_push = drv_inlet_retry(&driver->inlet);
    if (driver->last_push != DRV_PUSHED) return;
    input = fx_input(delivery->system, ACT_LEFT, delivery->head.seq, &ask);
    driver->last_push = drv_inlet_push(&driver->inlet, &input);
    driver->spin_left--;
    driver->spins++;
}

static uint8_t holding_mask(void) {
    uint8_t mask = 0;
    for (uint8_t index = 0; index < FIXTURE_DRIVERS; index++) {
        if (drv_inlet_holding(&fake_drivers[index].inlet)) mask |= (uint8_t)(1u << index);
    }
    return mask;
}

static bool inbox_is_full(uint16_t system) {
    if (system >= FIXTURE_SYSTEMS) return true;
    return evinbox_count(&loop_fx_host.inboxes[system]) >= loop_fixture_application.systems[system]->inbox_inputs;
}

static void check_first_offer(void) {
    const fake_driver *first = &fake_drivers[0];
    evhost_space space;
    if (!first->offer_first || !first->inlet.holding || (first->spin && first->spin_left > 0)) return;
    if (!evhost_space_read(&loop_fx_host, &space) || space.free_bytes < space.push_mark) return;
    if (!inbox_is_full(first->inlet.held_system)) first_unoffered++;
}

static bool fake_take(void *self, const evhost_delivery *delivery) {
    fake_driver *driver = self;
    fixture_ask ask;
    check_first_offer();
    remember(driver, delivery);
    spin_again(driver, delivery);
    if (take_log_count < TURN_LOG) take_held_log[take_log_count] = holding_mask();
    if (take_log_count < TURN_LOG) take_log[take_log_count++] = driver->number;
    if (driver->answer_again && delivery->again) {
        evhost_input input = fx_input(CALM, ACT_QUIET, UNKNOWN_BASE + delivery->head.seq, &ask);
        driver->last_push = drv_inlet_push(&driver->inlet, &input);
    }
    if (driver->refuse_at == 0 || driver->seen_count != driver->refuse_at) return true;
    driver->seen[(driver->seen_count - 1u) % FAKE_SEEN].refused = true;
    return false;
}

static uint32_t fake_idle(const void *self) {
    const fake_driver *driver = self;
    return driver->idle_ms;
}

static bool fake_busy(const void *self) {
    const fake_driver *driver = self;
    return driver->busy;
}

static void push_script(fake_driver *driver) {
    while (driver->script_next < driver->script_count && !drv_inlet_holding(&driver->inlet)) {
        const fake_push *step = &driver->script[driver->script_next];
        fixture_ask ask;
        evhost_input input = fx_input(step->system, step->act, step->value, &ask);
        driver->last_push = drv_inlet_push(&driver->inlet, &input);
        if (driver->last_push == DRV_STOPPED) return;
        driver->script_next++;
    }
}

static bool floods_more(const fake_driver *driver) {
    if (!driver->flood || drv_inlet_holding(&driver->inlet)) return false;
    return !driver->flood_capped || driver->flood_left > 0;
}

static void flood(fake_driver *driver) {
    while (floods_more(driver)) {
        fixture_ask ask;
        evhost_input input = fx_input(driver->flood_system, ACT_LEFT, driver->floods, &ask);
        driver->last_push = drv_inlet_push(&driver->inlet, &input);
        if (driver->last_push == DRV_STOPPED) return;
        driver->floods++;
        if (driver->flood_capped) driver->flood_left--;
    }
}

static void fake_turn(void *self, const drv_turn *turn) {
    fake_driver *driver = self;
    if (driver->number == 0 && fake_turn_hook != NULL) fake_turn_hook();
    driver->turns[driver->turn_count % FAKE_TURNS] = *turn;
    driver->turn_count++;
    if (turn_log_count < TURN_LOG) turn_log[turn_log_count++] = driver->number;
    fx_advance(driver->spend_ms);
    driver->last_push = drv_inlet_retry(&driver->inlet);
    if (driver->last_push == DRV_PUSHED) push_script(driver);
    if (driver->last_push == DRV_PUSHED && driver->script_next == driver->script_count) flood(driver);
}

drv fake_port(fake_driver *driver) {
    drv port = {.self = driver, .take = fake_take, .idle_ms = fake_idle, .turn = fake_turn, .busy = fake_busy,
                .inlet = driver->offer_first ? &driver->inlet : NULL};
    return port;
}

void fake_script(fake_driver *driver, uint16_t system, uint32_t act, uint64_t value) {
    if (driver->script_count >= FAKE_SCRIPT) return;
    driver->script[driver->script_count++] = (fake_push){.system = system, .act = act, .value = value};
}

uint32_t fake_count(const fake_driver *driver, uint16_t system, uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < driver->seen_count && index < FAKE_SEEN; index++) {
        if (driver->seen[index].system == system && driver->seen[index].kind == kind) found++;
    }
    return found;
}

bool fake_saw(const fake_driver *driver, uint16_t system, uint64_t seq, bool again) {
    for (uint32_t index = 0; index < driver->seen_count && index < FAKE_SEEN; index++) {
        const fake_seen *seen = &driver->seen[index];
        if (seen->system == system && seen->seq == seq && seen->again == again) return true;
    }
    return false;
}
