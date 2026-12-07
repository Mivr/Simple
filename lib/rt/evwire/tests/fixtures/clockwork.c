#include "lib/rt/evwire/tests/fixtures/clockwork.h"

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/tests/fixtures/fixtures.h"

static const ev_field wake_fields[] = {
    {.name = "after_s", .scalar = EV_U32, .offset = offsetof(work_wake, after_s), .count = 1},
    {.name = "from_s", .scalar = EV_U32, .offset = offsetof(work_wake, from_s), .count = 1},
};

static const ev_field work_mark_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(work_mark, value), .count = 1},
};

const ev_entry work_tick_entry = {.name = "clock.tick", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(work_mark), .fields = work_mark_fields, .field_count = 1};

const ev_entry work_wake_entry = {.name = "clock.wake", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(work_wake), .fields = wake_fields, .field_count = 2};

const ev_entry lookalike_wake_entry = {.name = "clock.wake", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = sizeof(work_wake), .fields = wake_fields, .field_count = 2};

const ev_entry calendar_event_entry = {.name = "calendar.event", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = sizeof(work_mark), .fields = work_mark_fields,
                                       .field_count = 1};

const ev_entry staff_roster_entry = {.name = "staff.roster", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(work_mark), .fields = work_mark_fields, .field_count = 1};

const ev_entry post_letter_entry = {.name = "post.letter", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(work_mark), .fields = work_mark_fields, .field_count = 1};

static const ev_entry *const clock_entries[] = {&work_tick_entry, &work_wake_entry};

const ev_catalog work_clock_library = {.name = "clock", .scope = EV_SCOPE_LIBRARY, .entries = clock_entries,
                                       .entry_count = 2};

static const ev_catalog *const listed_clock[] = {&work_clock_library};

static const ev_entry *const calendar_entries[] = {&calendar_event_entry, &work_tick_entry, &work_wake_entry};

const ev_catalog evwire_calendar_catalog = {.name = "venue.calendar", .scope = 1, .entries = calendar_entries,
                                     .entry_count = 3, .libraries = listed_clock, .library_count = 1};

const ev_catalog calendar_plain_catalog = {.name = "venue.calendar", .scope = 1, .entries = calendar_entries,
                                           .entry_count = 1};

static const ev_entry *const staff_entries[] = {&staff_roster_entry, &work_tick_entry, &work_wake_entry};

const ev_catalog evwire_staff_catalog = {.name = "venue.staff", .scope = 2, .entries = staff_entries, .entry_count = 3,
                                  .libraries = listed_clock, .library_count = 1};

static const ev_entry *const lookalike_entries[] = {&lookalike_wake_entry};

const ev_catalog lookalike_catalog = {.name = "venue.clock", .scope = 2, .entries = lookalike_entries,
                                      .entry_count = 1};

static const ev_entry *const post_entries[] = {&post_letter_entry, &work_tick_entry, &work_wake_entry};

const ev_catalog post_catalog = {.name = "outpost.post", .scope = 3, .entries = post_entries, .entry_count = 3,
                                 .libraries = listed_clock, .library_count = 1};

static const ev_emit shifts_event_emits[] = {{.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &work_wake_entry}};

static const ev_handler shifts_handlers[] = {
    {.kind = WORK_SLOT_EVENT, .least = sizeof(work_mark), .entry = &calendar_event_entry, .handle = fix_handle,
     .emits = shifts_event_emits, .emit_count = 1},
};

static const ev_fold shifts_folds[] = {
    {.kind = WORK_SLOT_EVENT, .least = sizeof(work_mark), .entry = &calendar_event_entry, .fold = fix_fold},
    {.kind = STAFF_CLOCK_WAKE, .least = sizeof(work_wake), .entry = &work_wake_entry, .fold = fix_fold},
};

static const ev_selector shifts_selectors[] = {
    {.name = "staff.shifts", .offset = 0, .bytes = WORK_SHIFTS_BYTES, .folds = shifts_folds, .fold_count = 2},
};

static const ev_read shifts_reads[] = {{.selector = "staff.shifts", .bytes = WORK_SHIFTS_BYTES}};

static const ev_entry *const shifts_slots[] = {&calendar_event_entry, &work_wake_entry};

const ev_module evwire_shifts_module = {.name = "staff.shifts", .handlers = shifts_handlers, .handler_count = 1,
                                 .reads = shifts_reads, .read_count = 1, .selectors = shifts_selectors,
                                 .selector_count = 1, .slots = shifts_slots, .slot_count = 2,
                                 .state_bytes = WORK_SHIFTS_BYTES, .scratch_bytes = 64};

static _Alignas(8) unsigned char shifts_state[WORK_SHIFTS_BYTES];
static const ev_bind shifts_binds[] = {{.slot = 0, .kind = CALENDAR_EVENT}};

static const ev_instance staff_instances[] = {
    {.module = &evwire_shifts_module, .state = shifts_state, .state_bytes = WORK_SHIFTS_BYTES, .binds = shifts_binds,
     .bind_count = 1},
};

static const ev_subsystem venue_subsystems[] = {
    {.name = "calendar", .catalog = &evwire_calendar_catalog},
    {.name = "staff", .catalog = &evwire_staff_catalog, .instances = staff_instances, .instance_count = 1},
};

static const ev_kind_ref venue_inputs[] = {{.kind = CALENDAR_EVENT, .entry = &calendar_event_entry}};

static const ev_kind_ref venue_outlets[] = {{.kind = STAFF_CLOCK_WAKE, .entry = &work_wake_entry}};

static const ev_system venue_system = {.name = "venue", .subsystems = venue_subsystems, .subsystem_count = 2,
                                       .inputs = venue_inputs, .input_count = 1, .outlets = venue_outlets,
                                       .outlet_count = 1, .step_bytes = 1024, .inbox_bytes = 8192,
                                       .inbox_inputs = 64};

static const ev_subsystem outpost_subsystems[] = {{.name = "post", .catalog = &post_catalog}};

static const ev_system outpost_system = {.name = "outpost", .subsystems = outpost_subsystems, .subsystem_count = 1,
                                         .step_bytes = 1024};

static const ev_system *const clockwork_systems[] = {&venue_system, &outpost_system};

const ev_application clockwork_application = {.name = "clockwork", .systems = clockwork_systems, .system_count = 2};
