#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/clock/tests/kit.h"

enum {
    OPERATIONS_MOST = 48,
    RESTARTS_MOST = 2,
    REFUSALS_MOST = 24,
    NO_FRONT = 0xFFFF,
    PICKS = 8,
    ENTRY_TICK = ACT_HIGH + 1
};

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

typedef struct model_binding {
    uint32_t due;
    uint32_t last;
    uint32_t asked;
    bool held;
    bool ticked;
    uint32_t seen;
    uint64_t sum;
} model_binding;

typedef struct model_entry {
    uint32_t act;
    uint32_t after;
    uint16_t binding;
} model_entry;

typedef struct model_inbox {
    model_entry entries[KIT_INBOX_INPUTS];
    uint32_t count;
} model_inbox;

typedef struct model_outlet {
    uint32_t act;
    uint32_t after;
    uint32_t from;
    uint16_t binding;
    uint16_t system;
} model_outlet;

typedef struct model_group {
    model_outlet outlets[KIT_GROUP_STEPS];
    uint32_t count;
    uint32_t steps;
    uint16_t last;
    bool refused;
} model_group;

typedef struct fuzz_model {
    model_binding bindings[KIT_BINDINGS];
    model_inbox inboxes[KIT_SYSTEMS];
    uint64_t origin;
    uint64_t top;
    uint32_t now;
    uint32_t refusals;
    uint16_t front;
    uint8_t mode;
    uint8_t restarts;
    bool started;
    bool refused;
    bool low;
} fuzz_model;

static const uint16_t SYSTEM_OF[KIT_BINDINGS] = {BAND, BAND, SOLO};
static const uint16_t WAKE_OF[KIT_BINDINGS] = {BEAT_WAKE, DRUM_WAKE, HORN_WAKE};
static const uint16_t ANSWER_OF[KIT_SYSTEMS] = {BEAT, HORN, NO_FRONT};
static const uint32_t ROOM_OF[KIT_SYSTEMS] = {KIT_INBOX_INPUTS, SOLO_INBOX_INPUTS, KIT_INBOX_INPUTS};
static const uint32_t AFTERS[PICKS] = {0, 1, 2, 3, 60, 3600, UINT32_MAX - 1u, UINT32_MAX};
static fuzz_model model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static uint32_t next_word(fuzz_bytes *bytes) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4; index++) value = value << 8 | next_byte(bytes);
    return value;
}

static uint32_t plus(uint32_t base, uint32_t seconds) {
    return seconds > UINT32_MAX - base ? UINT32_MAX : base + seconds;
}

static uint16_t next_system(uint16_t system) {
    return (uint16_t)((system + 1u) % KIT_SYSTEMS);
}

static uint32_t model_second(void) {
    uint64_t reading = kit_mono();
    uint64_t seconds;
    if (!model.started) return 0;
    model.top = reading > model.top ? reading : model.top;
    seconds = (model.top - model.origin) / 1000u;
    return seconds > UINT32_MAX ? UINT32_MAX : (uint32_t)seconds;
}

static void lower(model_binding *binding, uint32_t due) {
    if (binding->due == 0 || due < binding->due) binding->due = due;
}

static void lower_by_wake(uint16_t index, uint32_t after, uint32_t from) {
    uint32_t second = model_second();
    lower(&model.bindings[index], plus(from != 0 && from <= second ? from : second, after > 1 ? after : 1));
}

static void lower_by_refusal(uint16_t system) {
    uint32_t second = model_second();
    for (uint16_t index = 0; index < KIT_BINDINGS; index++) {
        if (SYSTEM_OF[index] == system) lower(&model.bindings[index], plus(second, 1));
    }
}

static void check_accessors(void) {
    for (uint16_t index = 0; index < KIT_BINDINGS; index++) {
        require(drvclock_due(&clock_kit_clock, index) == model.bindings[index].due);
        require(drvclock_last(&clock_kit_clock, index) == model.bindings[index].last);
        require(drvclock_holding(&clock_kit_clock, index) == model.bindings[index].held);
    }
}

static void deliver_wake(fuzz_bytes *bytes) {
    uint8_t choice = next_byte(bytes);
    uint8_t index = (uint8_t)(choice % KIT_BINDINGS);
    uint32_t after = (choice & 0x80u) != 0 ? next_word(bytes) : AFTERS[next_byte(bytes) % PICKS];
    uint8_t from_pick = next_byte(bytes);
    uint32_t from = from_pick % 4u == 0 ? 0 : from_pick % 4u == 1 ? model.bindings[index].last : next_word(bytes);
    evhost_delivery wake = kit_wake(SYSTEM_OF[index], WAKE_OF[index], after, from);
    wake.again = (choice & 0x40u) != 0;
    require(kit_take(wake));
    if (!wake.again) lower_by_wake(index, after, from);
}

static void deliver_refusal(fuzz_bytes *bytes) {
    static const uint16_t SYSTEMS[4] = {BAND, SOLO, CALM, EV_MAX_SYSTEMS - 1};
    uint8_t choice = next_byte(bytes);
    uint16_t system = SYSTEMS[choice % 4u];
    uint64_t cause = (choice & 0x10u) != 0 ? 0 : (uint64_t)next_word(bytes) + 1u;
    evhost_delivery refusal = clock_kit_refusal(system, cause, (choice & 0x20u) != 0 ? BAND : system);
    refusal.again = (choice & 0x40u) != 0;
    require(kit_take(refusal));
    if (!refusal.again && cause != 0) lower_by_refusal(system);
}

static bool has_room(uint16_t system, bool refused) {
    return !refused && model.inboxes[system].count < ROOM_OF[system];
}

static void enter(uint16_t system, model_entry entry) {
    model_inbox *inbox = &model.inboxes[system];
    inbox->entries[inbox->count++] = entry;
}

static void queue_ask(uint16_t system, uint8_t pick) {
    uint32_t act = pick % 3u;
    uint32_t after = AFTERS[(pick >> 2) % PICKS];
    bool room = has_room(system, model.refused);
    if (act == ACT_REFUSE && model.refusals >= REFUSALS_MOST) act = ACT_QUIET;
    model.refusals += act == ACT_REFUSE ? 1u : 0u;
    require(kit_push(system, act, after) == (room ? EVHOST_OK : EVHOST_FULL));
    if (room) enter(system, (model_entry){.act = act, .after = after, .binding = ANSWER_OF[system]});
}

static void queue_asks(fuzz_bytes *bytes) {
    uint8_t choice = next_byte(bytes);
    uint16_t system = (uint16_t)(choice % KIT_SYSTEMS);
    uint32_t count = 1u + (choice >> 2) % 4u;
    for (uint32_t index = 0; index < count; index++) queue_ask(system, next_byte(bytes));
}

static bool offered(const model_binding *binding) {
    if (binding->held) return true;
    if (model.mode == DRVCLOCK_DENSE) return !binding->ticked || model.now > binding->last;
    return binding->due != 0 && binding->due <= model.now && model.now > binding->last;
}

static clock_tick expected_tick(const model_binding *binding) {
    bool dense = model.mode == DRVCLOCK_DENSE;
    uint32_t counted = binding->ticked || !dense ? 1u : 0u;
    clock_tick tick = {.missed = model.now - binding->last - counted, .at_s = model.now, .asked_s = 0};
    if (!dense) tick.asked_s = binding->held ? binding->asked : model.now;
    return tick;
}

static void went_in(uint16_t index) {
    model_binding *binding = &model.bindings[index];
    clock_tick tick = expected_tick(binding);
    require(memcmp(&tick, kit_tick_at((uint8_t)index, binding->seen), sizeof tick) == 0);
    require(model.mode == DRVCLOCK_DENSE || (tick.asked_s > binding->last && tick.asked_s <= tick.at_s));
    binding->seen++;
    binding->sum += 1u + (uint64_t)tick.missed;
    binding->last = model.now;
    binding->due = binding->due <= model.now ? 0 : binding->due;
    binding->held = false;
    binding->ticked = true;
    enter(SYSTEM_OF[index], (model_entry){.act = ENTRY_TICK, .after = 0, .binding = index});
    if (model.front == index) model.front = NO_FRONT;
}

static void offer(uint16_t index) {
    model_binding *binding = &model.bindings[index];
    if (has_room(SYSTEM_OF[index], model.refused)) {
        went_in(index);
        return;
    }
    if (!binding->held) binding->asked = model.now;
    binding->held = true;
    if (model.front == NO_FRONT) model.front = index;
}

static void expect_turn(void) {
    uint16_t first = model.front;
    if (first != NO_FRONT) offer(first);
    for (uint16_t index = 0; index < KIT_BINDINGS; index++) {
        if (index != first && offered(&model.bindings[index])) offer(index);
    }
}

static void deliver_outlet(const model_outlet *outlet) {
    if (model.front != NO_FRONT && has_room(SYSTEM_OF[model.front], model.low)) went_in(model.front);
    if (outlet->act == ACT_WAKE) lower_by_wake(outlet->binding, outlet->after, outlet->from);
    if (outlet->act == ACT_REFUSE) lower_by_refusal(outlet->system);
}

static model_entry take_entry(uint16_t system) {
    model_inbox *inbox = &model.inboxes[system];
    model_entry entry = inbox->entries[0];
    inbox->count--;
    memmove(inbox->entries, inbox->entries + 1, inbox->count * sizeof entry);
    return entry;
}

static void expect_step(model_group *group, uint16_t system) {
    model_entry entry = take_entry(system);
    model_outlet outlet = {.act = entry.act, .after = entry.after, .from = 0, .binding = entry.binding,
                           .system = system};
    group->steps++;
    group->last = system;
    if (entry.act == ENTRY_TICK) {
        bool answers = entry.binding == DRUM && kit_drum_every_s != 0;
        outlet = (model_outlet){.act = answers ? ACT_WAKE : ACT_QUIET, .after = kit_drum_every_s,
                                .from = model.now, .binding = DRUM, .system = system};
    }
    if (outlet.act == ACT_QUIET || (outlet.act == ACT_WAKE && outlet.binding == NO_FRONT)) return;
    group->outlets[group->count++] = outlet;
    group->refused = outlet.act == ACT_REFUSE;
}

static uint16_t expect_group(uint16_t system) {
    static model_group group;
    uint32_t idle = 0;
    memset(&group, 0, sizeof group);
    group.last = system;
    while (!group.refused && idle < KIT_SYSTEMS && group.steps < KIT_GROUP_STEPS) {
        bool ready = model.inboxes[system].count > 0;
        idle = ready ? 0 : idle + 1u;
        if (ready) expect_step(&group, system);
        system = next_system(system);
    }
    for (uint32_t index = 0; index < group.count; index++) deliver_outlet(&group.outlets[index]);
    return next_system(group.last);
}

static bool any_queued(void) {
    for (uint16_t system = 0; system < KIT_SYSTEMS; system++) {
        if (model.inboxes[system].count > 0) return true;
    }
    return false;
}

static void expect_run(uint16_t last) {
    uint16_t system = last >= KIT_SYSTEMS ? 0 : next_system(last);
    while (any_queued()) system = expect_group(system);
    for (uint16_t index = 0; index < KIT_BINDINGS; index++) {
        require(kit_ticks_of((uint8_t)index) == model.bindings[index].seen);
    }
}

static void hold_space_low(void) {
    evhost_space space;
    if (!model.low) return;
    require(evhost_space_read(&clock_kit_host, &space));
    kit_space_left(space.step_mark / 2u + space.push_mark / 2u);
}

static void turn(void) {
    drvloop_rc result;
    uint16_t last = clock_kit_host.last_system;
    if (!model.started) {
        model.started = true;
        model.origin = kit_mono() > model.top ? kit_mono() : model.top;
    }
    model.now = model_second();
    hold_space_low();
    result = clock_kit_turn();
    require(result == DRVLOOP_OK || result == DRVLOOP_LOW_SPACE);
    require(kit_loop.host_rc != EVHOST_LOW_SPACE);
    expect_turn();
    expect_run(last);
    model.refused = model.low;
}

static void check_sums(void) {
    for (uint16_t index = 0; index < KIT_BINDINGS; index++) {
        const model_binding *binding = &model.bindings[index];
        uint64_t covered = model.mode == DRVCLOCK_DENSE ? 1u : 0u;
        if (binding->ticked) require(binding->sum == (uint64_t)binding->last + covered);
    }
}

static void restart(void) {
    uint8_t mode = model.mode;
    uint8_t restarts = model.restarts;
    uint32_t refusals = model.refusals;
    uint32_t every = kit_drum_every_s;
    uint32_t seen[KIT_BINDINGS];
    check_sums();
    for (uint16_t index = 0; index < KIT_BINDINGS; index++) seen[index] = model.bindings[index].seen;
    kit_space_back();
    require(clock_kit_restart());
    kit_drum_every_s = every;
    memset(&model, 0, sizeof model);
    model.mode = mode;
    model.restarts = (uint8_t)(restarts + 1u);
    model.refusals = refusals;
    model.front = NO_FRONT;
    for (uint16_t index = 0; index < KIT_BINDINGS; index++) model.bindings[index].seen = seen[index];
}

static void move_clock(fuzz_bytes *bytes, uint8_t kind) {
    uint8_t amount = next_byte(bytes);
    if (kind == 0) kit_advance((uint64_t)amount * 13u % 3000u);
    if (kind == 1) kit_mono_set(kit_mono() + ((uint64_t)amount << (amount % 34u)) * 1000u);
    if (kind == 2) kit_rewind((uint64_t)amount * 97u);
}

static void operate(fuzz_bytes *bytes) {
    uint8_t operation = next_byte(bytes) % 9u;
    if (operation <= 2) {
        move_clock(bytes, operation);
        turn();
    } else if (operation == 3 || operation == 4) {
        deliver_wake(bytes);
    } else if (operation == 5) {
        deliver_refusal(bytes);
    } else if (operation == 6) {
        queue_asks(bytes);
    } else if (operation == 7) {
        model.low = !model.low;
        if (!model.low) kit_space_back();
    } else if (model.restarts < RESTARTS_MOST) {
        restart();
    }
    check_accessors();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    uint8_t first;
    memset(&model, 0, sizeof model);
    model.front = NO_FRONT;
    clock_kit_reset();
    first = next_byte(&bytes);
    model.mode = (first & 1u) != 0 ? DRVCLOCK_DENSE : DRVCLOCK_ASKED;
    kit_mode(model.mode);
    kit_drum_every_s = AFTERS[(first >> 1) % PICKS];
    clock_kit_set.check_states = false;
    require(clock_kit_open());
    for (uint32_t index = 0; index < OPERATIONS_MOST && bytes.position < bytes.size; index++) operate(&bytes);
    check_sums();
    return 0;
}
