#include "tools/bench/perf/perf.h"

static void put_number(core_buf_t *out, uint64_t value) {
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, value);
}

static void print_entry(const evplan *plan, uint16_t system, uint16_t kind, core_buf_t *out) {
    const evplan_kind *known = evplan_kind_of(plan, system, kind);
    if (known == NULL || known->entry == NULL) {
        return;
    }
    core_buf_put_str(out, core_str_from_cstr("entry"));
    put_number(out, system + 1u);
    put_number(out, kind);
    put_number(out, known->entry->fixed_bytes);
    put_number(out, known->entry->tail_max_bytes);
    put_number(out, known->fold_count);
    put_number(out, known->handler_count);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(known->entry->name));
    core_buf_put_char(out, '\n');
}

static void print_states(const evplan *plan, uint16_t system, core_buf_t *out) {
    uint16_t count = evplan_instance_count(plan, system);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(plan, system, number);
        if (instance == NULL || instance->module == NULL) {
            continue;
        }
        core_buf_put_str(out, core_str_from_cstr("state"));
        put_number(out, system + 1u);
        put_number(out, number);
        put_number(out, instance->module->state_bytes);
        core_buf_put_char(out, ' ');
        core_buf_put_str(out, core_str_from_cstr(instance->module->name));
        core_buf_put_char(out, '\n');
    }
}

static void print_system(const evplan *plan, uint16_t system, core_buf_t *out) {
    const evplan_system *built = &plan->systems[system];
    print_states(plan, system, out);
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        for (uint16_t index = 0; index < built->scope_entries[scope]; index++) {
            print_entry(plan, system, (uint16_t)(scope * EV_SCOPE_KINDS + index), out);
        }
    }
}

static bool build(perf_plan_room *room) {
    evplan_args args = {.application = &club_application, .mode = EVWIRE_STRICT,
                        .tables = {.kinds = room->kinds, .kind_cap = CLUB_PLAN_KINDS, .refs = room->refs,
                                   .ref_cap = CLUB_PLAN_REFS, .instances = room->instances,
                                   .instance_cap = CLUB_PLAN_INSTANCES}};
    return evplan_build(&room->plan, &args, &room->wiring) == EVPLAN_OK;
}

bool perf_entries_print(perf_plan_room *room, core_buf_t *out) {
    if (room == NULL || out == NULL || !build(room)) {
        return false;
    }
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        print_system(&room->plan, system, out);
    }
    return !core_buf_overflow(out);
}
