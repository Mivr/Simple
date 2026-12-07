#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/fixture.h"

enum {
    WIDE_ENTRIES = 4096,
    WIDE_NAME_BYTES = 16,
    WIDE_ROWS = FIXTURE_WIDE_ROWS,
    WIDE_SELECTORS = 8,
    WIDE_STATE_BYTES = 64,
    CROWD_MODULES = 21,
    CROWD_SHARED = 9,
    DIGITS = 4
};

typedef struct wide_value {
    uint64_t value;
} wide_value;

static char wide_names[WIDE_ENTRIES][WIDE_NAME_BYTES];
static ev_entry wide_entries[WIDE_ENTRIES];
static const ev_entry *wide_listed[WIDE_ENTRIES];
static ev_catalog wide_catalog;
static ev_handler wide_handlers[WIDE_ROWS];
static ev_fold wide_folds[WIDE_ROWS];
static char wide_selector_names[2][WIDE_SELECTORS][WIDE_NAME_BYTES];
static ev_selector wide_selectors[2][WIDE_SELECTORS];
static _Alignas(8) unsigned char wide_states[2][WIDE_STATE_BYTES];
static ev_module wide_modules[3];
static ev_instance wide_instances[3];
static ev_subsystem wide_subsystem;
static const ev_field wide_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(wide_value, value), .count = 1},
};

static void wide_handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void wide_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static void spell(char *name, const char *stem, uint32_t number) {
    size_t length = strlen(stem);
    memcpy(name, stem, length);
    for (uint32_t digit = DIGITS; digit > 0; digit--) {
        name[length + digit - 1] = (char)('0' + number % 10u);
        number /= 10u;
    }
    name[length + DIGITS] = '\0';
}

static void fill_entries(uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        spell(wide_names[index], "wide.e", index);
        wide_entries[index] = (ev_entry){.name = wide_names[index], .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(wide_value), .fields = wide_fields, .field_count = 1};
        wide_listed[index] = &wide_entries[index];
    }
    wide_catalog = (ev_catalog){.name = "fixture.wide", .scope = 1, .entries = wide_listed, .entry_count = count};
}

static void fill_rows(void) {
    for (uint16_t index = 0; index < WIDE_ROWS; index++) {
        const ev_entry *entry = &wide_entries[index];
        uint16_t kind = (uint16_t)(EV_SCOPE_KINDS + index);
        wide_handlers[index] = (ev_handler){.kind = kind, .least = sizeof(wide_value), .entry = entry,
                                            .handle = wide_handle};
        wide_folds[index] = (ev_fold){.kind = kind, .least = sizeof(wide_value), .entry = entry, .fold = wide_fold};
    }
}

static void fill_module(uint32_t number, const char *stem, uint16_t selectors, uint16_t last_folds) {
    for (uint16_t index = 0; index < selectors; index++) {
        char *name = wide_selector_names[number][index];
        size_t length = strlen(stem);
        memcpy(name, stem, length);
        name[length] = (char)('0' + index);
        name[length + 1] = '\0';
        wide_selectors[number][index] = (ev_selector){.name = name, .offset = index * 8u, .bytes = 8,
                                                      .folds = wide_folds, .fold_count = WIDE_ROWS};
    }
    if (selectors > 0) wide_selectors[number][selectors - 1].fold_count = last_folds;
}

static void seat_module(uint32_t number, const char *name, uint16_t selectors) {
    wide_modules[number] = (ev_module){.name = name, .handlers = wide_handlers, .handler_count = WIDE_ROWS,
                                       .selectors = wide_selectors[number], .selector_count = selectors,
                                       .state_bytes = WIDE_STATE_BYTES};
    wide_instances[number] = (ev_instance){.module = &wide_modules[number], .state = wide_states[number],
                                           .state_bytes = WIDE_STATE_BYTES};
}

const ev_subsystem *fixture_wide(const fixture_wide_shape *shape) {
    uint16_t instances = 1;
    fill_entries(shape->entries);
    wide_modules[2] = (ev_module){.name = "wide.idle"};
    wide_instances[2] = (ev_instance){.module = &wide_modules[2]};
    if (shape->entries >= WIDE_ROWS) {
        fill_rows();
        fill_module(0, "wide.a", 7, WIDE_ROWS);
        fill_module(1, "wide.b", shape->extra_fold ? 8 : 7, shape->extra_fold ? 1 : WIDE_ROWS);
        seat_module(0, "wide.alpha", 7);
        seat_module(1, "wide.beta", shape->extra_fold ? 8 : 7);
        instances = 3;
    }
    wide_subsystem = (ev_subsystem){.name = "wide", .catalog = &wide_catalog,
                                    .instances = instances == 3 ? wide_instances : &wide_instances[2],
                                    .instance_count = instances};
    return &wide_subsystem;
}

const ev_catalog *fixture_wide_catalog(void) {
    return &wide_catalog;
}

static char crowd_names[CROWD_MODULES][WIDE_NAME_BYTES];
static ev_module crowd_modules[CROWD_MODULES];
static ev_instance crowd_instances[CROWD_MODULES];
static char shared_names[CROWD_SHARED][WIDE_NAME_BYTES];
static ev_module shared_modules[CROWD_SHARED];
static ev_instance shared_instances[CROWD_SHARED];
static const ev_entry crowd_entry = {.name = "crowd.tick", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(wide_value), .fields = wide_fields, .field_count = 1};
static const ev_entry *const crowd_listed[] = {&crowd_entry};
static const ev_catalog crowd_catalog = {.name = "fixture.crowd", .scope = 1, .entries = crowd_listed,
                                         .entry_count = 1};
static ev_subsystem crowd_subsystem;

const ev_subsystem *fixture_crowd(uint16_t instances) {
    for (uint16_t index = 0; index < CROWD_MODULES; index++) {
        spell(crowd_names[index], "crowd.m", index);
        crowd_modules[index] = (ev_module){.name = crowd_names[index]};
        crowd_instances[index] = (ev_instance){.module = &crowd_modules[index]};
    }
    crowd_subsystem = (ev_subsystem){.name = "crowd", .catalog = &crowd_catalog, .instances = crowd_instances,
                                     .instance_count = instances};
    return &crowd_subsystem;
}

const ev_instance *fixture_crowd_shared(void) {
    for (uint16_t index = 0; index < CROWD_SHARED; index++) {
        spell(shared_names[index], "fixture.s", index);
        shared_modules[index] = (ev_module){.name = shared_names[index]};
        shared_instances[index] = (ev_instance){.module = &shared_modules[index]};
    }
    return shared_instances;
}
