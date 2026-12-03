#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/tests/fixture_app.h"

static const ev_field call_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(fixture_call, person), .count = 1, .bounded = true,
     .low = 0, .high = PERSON_HIGH},
    {.name = "toolset", .scalar = EV_U16, .offset = offsetof(fixture_call, toolset), .count = 1},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(fixture_call, tool), .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(fixture_note, key), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(fixture_note, amount), .count = 1, .bounded = true,
     .low = AMOUNT_LOW, .high = AMOUNT_HIGH},
    {.name = "mark", .scalar = EV_U32, .offset = offsetof(fixture_note, mark), .count = 1},
};

static const ev_field figure_fields[] = {
    {.name = "count", .scalar = EV_U64, .offset = offsetof(fixture_figure, count), .count = 1, .bounded = true,
     .low = 0, .high = FIGURE_COUNT_HIGH},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(fixture_figure, total), .count = 1},
};

static const ev_entry ledger_call_entry = {.name = "ledger.imported_call", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                           .fixed_bytes = sizeof(fixture_call), .fields = call_fields,
                                           .field_count = 3};

static const ev_entry ledger_noted_entry = {.name = "ledger.noted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                            .fixed_bytes = sizeof(fixture_note), .fields = note_fields,
                                            .field_count = 3};

static const ev_entry ledger_figure_entry = {.name = "ledger.figure", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                             .fixed_bytes = sizeof(fixture_figure), .fields = figure_fields,
                                             .field_count = 2};

static const ev_entry board_call_entry = {.name = "board.imported_call", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = sizeof(fixture_call), .fields = call_fields, .field_count = 3};

static const ev_entry board_posted_entry = {.name = "board.posted", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                            .fixed_bytes = sizeof(fixture_note), .fields = note_fields,
                                            .field_count = 3};

static const ev_entry *const ledger_entries[] = {&ledger_call_entry, &ledger_noted_entry, &ledger_figure_entry};

static const ev_catalog ledger_catalog = {.name = "east.ledger", .scope = 1, .entries = ledger_entries,
                                          .entry_count = 3};

static const ev_entry *const board_entries[] = {&board_call_entry, &board_posted_entry};

static const ev_catalog board_catalog = {.name = "west.board", .scope = 1, .entries = board_entries,
                                         .entry_count = 2};

static const ev_entry *const west_foreign_entries[] = {&ledger_noted_entry, &ledger_figure_entry};

static const ev_catalog west_foreign = {.name = "west.foreign", .scope = EV_SCOPE_FOREIGN,
                                        .entries = west_foreign_entries, .entry_count = 2};

static fixture_book book_state;
static fixture_wall wall_state;

fixture_book *fixture_book_state(void) {
    return &book_state;
}

fixture_wall *fixture_wall_state(void) {
    return &wall_state;
}

int64_t fixture_sum(int64_t total, int64_t amount) {
    if (amount > 0 && total > INT64_MAX - amount) return INT64_MAX;
    if (amount < 0 && total < INT64_MIN - amount) return INT64_MIN;
    return total + amount;
}

static uint64_t counted(uint64_t count) {
    return count == UINT64_MAX ? count : count + 1u;
}

static void ledger_on_input(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void book_on_call(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_book *book = state;
    (void)head;
    (void)payload;
    book->calls = counted(book->calls);
}

static void book_on_noted(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_book *book = state;
    fixture_note note;
    memcpy(&note, payload, sizeof note);
    (void)head;
    book->noted = counted(book->noted);
    book->total = fixture_sum(book->total, note.amount);
}

static void book_on_figure(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_book *book = state;
    fixture_figure figure;
    memcpy(&figure, payload, sizeof figure);
    (void)head;
    book->figures = counted(book->figures);
    book->figure_total = fixture_sum(book->figure_total, figure.total);
}

static const ev_handler ledger_handlers[] = {
    {.kind = LEDGER_NOTED, .least = sizeof(fixture_note), .entry = &ledger_noted_entry, .handle = ledger_on_input},
    {.kind = LEDGER_FIGURE, .least = sizeof(fixture_figure), .entry = &ledger_figure_entry,
     .handle = ledger_on_input},
};

static const ev_fold book_folds[] = {
    {.kind = LEDGER_CALL, .least = sizeof(fixture_call), .entry = &ledger_call_entry, .fold = book_on_call},
    {.kind = LEDGER_NOTED, .least = sizeof(fixture_note), .entry = &ledger_noted_entry, .fold = book_on_noted},
    {.kind = LEDGER_FIGURE, .least = sizeof(fixture_figure), .entry = &ledger_figure_entry, .fold = book_on_figure},
};

static const ev_selector book_selectors[] = {
    {.name = "ledger.book", .offset = 0, .bytes = sizeof(fixture_book), .folds = book_folds, .fold_count = 3},
};

static const ev_module ledger_book_module = {.name = "ledger.book", .handlers = ledger_handlers,
                                             .handler_count = 2, .selectors = book_selectors, .selector_count = 1,
                                             .state_bytes = sizeof(fixture_book)};

static void wall_on_call(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_wall *wall = state;
    (void)head;
    (void)payload;
    wall->calls = counted(wall->calls);
}

static void wall_on_posted(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_wall *wall = state;
    (void)head;
    (void)payload;
    wall->posted = counted(wall->posted);
}

static void wall_on_noted(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_wall *wall = state;
    fixture_note note;
    memcpy(&note, payload, sizeof note);
    (void)head;
    wall->noted = counted(wall->noted);
    wall->total = fixture_sum(wall->total, note.amount);
}

static void wall_on_figure(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_wall *wall = state;
    (void)head;
    (void)payload;
    wall->figures = counted(wall->figures);
}

static const ev_fold wall_folds[] = {
    {.kind = BOARD_CALL, .least = sizeof(fixture_call), .entry = &board_call_entry, .fold = wall_on_call},
    {.kind = BOARD_POSTED, .least = sizeof(fixture_note), .entry = &board_posted_entry, .fold = wall_on_posted},
    {.kind = WEST_NOTED, .least = sizeof(fixture_note), .entry = &ledger_noted_entry, .fold = wall_on_noted},
    {.kind = WEST_FIGURE, .least = sizeof(fixture_figure), .entry = &ledger_figure_entry, .fold = wall_on_figure},
};

static const ev_selector wall_selectors[] = {
    {.name = "board.wall", .offset = 0, .bytes = sizeof(fixture_wall), .folds = wall_folds, .fold_count = 4},
};

static const ev_module board_wall_module = {.name = "board.wall", .selectors = wall_selectors, .selector_count = 1,
                                            .state_bytes = sizeof(fixture_wall)};

static const ev_instance ledger_instances[] = {
    {.module = &ledger_book_module, .state = &book_state, .state_bytes = sizeof(fixture_book)},
};

static const ev_instance board_instances[] = {
    {.module = &board_wall_module, .state = &wall_state, .state_bytes = sizeof(fixture_wall)},
};

static const ev_subsystem east_subsystems[] = {
    {.name = "ledger", .catalog = &ledger_catalog, .instances = ledger_instances, .instance_count = 1},
};

static const ev_subsystem west_subsystems[] = {
    {.name = "board", .catalog = &board_catalog, .instances = board_instances, .instance_count = 1},
};

static const ev_kind_ref east_inputs[] = {
    {.kind = LEDGER_NOTED, .entry = &ledger_noted_entry},
    {.kind = LEDGER_FIGURE, .entry = &ledger_figure_entry},
};

static const ev_system east_system = {.name = "east", .subsystems = east_subsystems, .subsystem_count = 1,
                                      .inputs = east_inputs, .input_count = 2, .step_bytes = FIXTURE_STEP_BYTES,
                                      .inbox_bytes = 4096, .inbox_inputs = 4};

static const ev_system west_system = {.name = "west", .subsystems = west_subsystems, .subsystem_count = 1,
                                      .foreign = &west_foreign, .step_bytes = FIXTURE_STEP_BYTES};

static const ev_system *const fixture_systems[] = {&east_system, &west_system};

static const ev_route fixture_routes[] = {
    {.from = EAST, .from_kind = LEDGER_NOTED, .into = WEST, .into_kind = WEST_NOTED, .entry = &ledger_noted_entry},
    {.from = EAST, .from_kind = LEDGER_FIGURE, .into = WEST, .into_kind = WEST_FIGURE,
     .entry = &ledger_figure_entry},
};

const ev_application fixture_app = {.name = "fixture", .systems = fixture_systems, .system_count = 2,
                                    .routes = fixture_routes, .route_count = 2};

static const ev_entry board_spare_entry = {.name = "board.spare", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                           .fixed_bytes = sizeof(fixture_call), .fields = call_fields,
                                           .field_count = 3};

static const ev_field odd_call_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(fixture_call, person), .count = 1},
    {.name = "kit", .scalar = EV_U16, .offset = offsetof(fixture_call, toolset), .count = 1},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(fixture_call, tool), .count = 1},
};

static const ev_entry board_short_call_entry = {.name = "board.imported_call", .border = EV_INTERNAL,
                                                .use = EV_CONSUMED, .fixed_bytes = sizeof(fixture_call),
                                                .fields = odd_call_fields, .field_count = 3};

static const ev_entry *const spare_entries[] = {&board_spare_entry, &board_posted_entry};

static const ev_entry *const short_entries[] = {&board_short_call_entry, &board_posted_entry};

static const ev_catalog spare_catalog = {.name = "west.board", .scope = 1, .entries = spare_entries,
                                         .entry_count = 2};

static const ev_catalog short_catalog = {.name = "west.board", .scope = 1, .entries = short_entries,
                                         .entry_count = 2};

static const ev_selector plain_selectors[] = {
    {.name = "board.wall", .offset = 0, .bytes = sizeof(fixture_wall), .folds = wall_folds + 1, .fold_count = 3},
};

static const ev_module board_plain_module = {.name = "board.wall", .selectors = plain_selectors,
                                             .selector_count = 1, .state_bytes = sizeof(fixture_wall)};

static const ev_instance plain_instances[] = {
    {.module = &board_plain_module, .state = &wall_state, .state_bytes = sizeof(fixture_wall)},
};

static const ev_subsystem spare_subsystems[] = {
    {.name = "board", .catalog = &spare_catalog, .instances = plain_instances, .instance_count = 1},
};

static const ev_subsystem short_subsystems[] = {
    {.name = "board", .catalog = &short_catalog, .instances = plain_instances, .instance_count = 1},
};

static const ev_system spare_system = {.name = "west", .subsystems = spare_subsystems, .subsystem_count = 1,
                                       .foreign = &west_foreign, .step_bytes = FIXTURE_STEP_BYTES};

static const ev_system short_system = {.name = "west", .subsystems = short_subsystems, .subsystem_count = 1,
                                       .foreign = &west_foreign, .step_bytes = FIXTURE_STEP_BYTES};

static const ev_system *const spare_systems[] = {&east_system, &spare_system};

static const ev_system *const short_systems[] = {&east_system, &short_system};

const ev_application fixture_app_uncalled = {.name = "fixture", .systems = spare_systems, .system_count = 2,
                                             .routes = fixture_routes, .route_count = 2};

const ev_application fixture_app_miscalled = {.name = "fixture", .systems = short_systems, .system_count = 2,
                                              .routes = fixture_routes, .route_count = 2};
