#include <string.h>

#include "tools/bench/phase3/phase3_new.h"

static const char clock_tick[] = "clock.tick";

static uint64_t larger(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t input_bound(const evplan *plan, uint16_t system) {
    const ev_system *declared = club_application.systems[system];
    uint64_t bound = evplan_step_bound(plan, system, EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < declared->input_count; index++) {
        bound = larger(bound, evplan_step_bound(plan, system, declared->inputs[index].kind, false));
    }
    return bound;
}

uint64_t phase3_step_bound(const evplan *plan, uint16_t system) {
    uint64_t bound = larger(input_bound(plan, system), evplan_step_bound(plan, system, EV_KIND_STEP_REFUSED, true));
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->into == system) {
            bound = larger(bound, evplan_step_bound(plan, system, route->into_kind, true));
        }
    }
    return bound;
}

static void put_word(core_buf_t *out, const char *word, uint64_t value) {
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(word));
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, value);
}

static void print_system(const evplan *plan, uint16_t system, core_buf_t *out) {
    const ev_system *declared = club_application.systems[system];
    core_buf_put_str(out, core_str_from_cstr("system "));
    core_buf_put_u64(out, system + 1u);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(declared->name));
    put_word(out, "step_bytes", declared->step_bytes);
    put_word(out, "inbox_inputs", declared->inbox_inputs);
    put_word(out, "bound", phase3_step_bound(plan, system));
    core_buf_put_char(out, '\n');
}

static void print_marks(core_buf_t *out) {
    phase3_marks marks = phase3_marks_of();
    core_buf_put_str(out, core_str_from_cstr("marks"));
    put_word(out, "floor", marks.floor);
    put_word(out, "step", marks.step);
    put_word(out, "drain", marks.drain);
    put_word(out, "push", marks.push);
    core_buf_put_char(out, '\n');
}

static void print_tick(uint16_t system, uint16_t kind, core_buf_t *out) {
    const ev_system *declared = club_application.systems[system];
    uint16_t scope = (uint16_t)(kind / EV_SCOPE_KINDS);
    core_buf_put_str(out, core_str_from_cstr("tick "));
    core_buf_put_u64(out, system + 1u);
    core_buf_put_char(out, ' ');
    if (scope >= EV_SCOPE_FIRST_SUBSYSTEM && scope <= declared->subsystem_count) {
        core_buf_put_str(out, core_str_from_cstr(declared->subsystems[scope - 1u].name));
    } else {
        core_buf_put_u64(out, kind);
    }
    core_buf_put_char(out, '\n');
}

static void print_ticks(uint16_t system, core_buf_t *out) {
    const ev_system *declared = club_application.systems[system];
    for (uint16_t index = 0; index < declared->input_count; index++) {
        const ev_kind_ref *input = &declared->inputs[index];
        if (input->entry != NULL && strcmp(input->entry->name, clock_tick) == 0) {
            print_tick(system, input->kind, out);
        }
    }
}

static void print_kind(const evplan *plan, uint16_t system, uint16_t kind, core_buf_t *out) {
    const evplan_kind *known = evplan_kind_of(plan, system, kind);
    if (known == NULL || known->entry == NULL) {
        return;
    }
    core_buf_put_str(out, core_str_from_cstr("kind "));
    core_buf_put_u64(out, system + 1u);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, kind);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(known->entry->name));
    core_buf_put_char(out, '\n');
}

static void print_kinds(const evplan *plan, uint16_t system, core_buf_t *out) {
    const evplan_system *built = &plan->systems[system];
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        for (uint16_t index = 0; index < built->scope_entries[scope]; index++) {
            print_kind(plan, system, (uint16_t)(scope * EV_SCOPE_KINDS + index), out);
        }
    }
}

bool phase3_plan_print(phase3_plan_room *room, core_buf_t *out) {
    evplan_args args = {.application = &club_application, .mode = EVWIRE_STRICT,
                        .tables = {.kinds = room->kinds, .kind_cap = CLUB_PLAN_KINDS, .refs = room->refs,
                                   .ref_cap = CLUB_PLAN_REFS, .instances = room->instances,
                                   .instance_cap = CLUB_PLAN_INSTANCES}};
    if (evplan_build(&room->plan, &args, &room->wiring) != EVPLAN_OK) {
        return false;
    }
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        print_system(&room->plan, system, out);
    }
    print_marks(out);
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        print_ticks(system, out);
    }
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        print_kinds(&room->plan, system, out);
    }
    return !core_buf_overflow(out);
}
