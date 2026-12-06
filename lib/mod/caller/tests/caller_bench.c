#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/caller/tests/caller_bench.h"
#include "lib/view/caller/caller.h"

typedef struct bench_frame {
    unsigned char before[CALLER_BENCH_GUARD_BYTES];
    caller_state state;
    unsigned char after[CALLER_BENCH_GUARD_BYTES];
} bench_frame;

static const ev_entry *const bench_entries[] = {&caller_ask_entry, &caller_known_entry, &caller_gone_entry,
                                                &caller_refused_entry};
static const ev_catalog *const bench_libraries[] = {&caller_library};
static const ev_catalog bench_catalog = {.name = "demo.mcp", .scope = CALLER_BENCH_SCOPE, .entries = bench_entries,
                                         .entry_count = 4, .libraries = bench_libraries, .library_count = 1};

static _Alignas(8) unsigned char bench_area[CALLER_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[CALLER_BENCH_JOURNAL_BYTES];
static _Alignas(8) bench_frame bench_state;
static ev_instance bench_instance;
static ev_subsystem bench_subsystem;
static ev_kind_ref bench_inputs[2];
static evtest_kit bench_kit;

evtest_kit *caller_bench_kit(void) {
    return &bench_kit;
}

bool caller_bench_open(void) {
    evtest_config config = {.system_name = "demo", .area = bench_area, .area_bytes = sizeof bench_area,
                            .system_number = 1, .module = "caller.directory"};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = 4096, .inputs = bench_inputs, .input_count = 2};
    memset(&bench_state, 0, sizeof bench_state);
    memset(bench_state.before, CALLER_BENCH_GUARD_FILL, sizeof bench_state.before);
    memset(bench_state.after, CALLER_BENCH_GUARD_FILL, sizeof bench_state.after);
    bench_inputs[0] = (ev_kind_ref){.kind = CALLER_BENCH_KNOWN, .entry = &caller_known_entry};
    bench_inputs[1] = (ev_kind_ref){.kind = CALLER_BENCH_GONE, .entry = &caller_gone_entry};
    bench_instance = (ev_instance){.module = &caller_module, .state = &bench_state.state,
                                   .state_bytes = sizeof bench_state.state};
    bench_subsystem = (ev_subsystem){.name = "mcp", .catalog = &bench_catalog, .instances = &bench_instance,
                                     .instance_count = 1};
    config.subsystem = &bench_subsystem;
    return evtest_kit_open(&bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

const caller_emails *caller_bench_emails(void) {
    return evtest_state(&bench_kit.bench, "caller.emails", NULL);
}

bool caller_bench_guards_hold(void) {
    for (unsigned index = 0; index < CALLER_BENCH_GUARD_BYTES; index++) {
        if (bench_state.before[index] != CALLER_BENCH_GUARD_FILL) return false;
        if (bench_state.after[index] != CALLER_BENCH_GUARD_FILL) return false;
    }
    return true;
}

void caller_bench_known_record(caller_bench_record *record, uint32_t person, const void *email, uint32_t email_bytes) {
    caller_known fixed = {.conn = 0, .person = person, .email_bytes = (uint16_t)email_bytes};
    uint32_t carried = email_bytes <= CALLER_EMAIL_MAX + 8u ? email_bytes : 0u;
    memset(record, 0, sizeof *record);
    memcpy(record->bytes, &fixed, sizeof fixed);
    if (carried > 0u) memcpy(record->bytes + sizeof fixed, email, carried);
    record->length = (uint32_t)sizeof fixed + carried;
}

void caller_bench_gone_record(caller_bench_record *record, uint32_t person) {
    caller_gone fixed = {.person = person};
    memset(record, 0, sizeof *record);
    memcpy(record->bytes, &fixed, sizeof fixed);
    record->length = (uint32_t)sizeof fixed;
}

evtest_rc caller_bench_fold(uint16_t kind, const caller_bench_record *record, bool stored) {
    evtest_event event = {.kind = kind, .len = record->length, .payload = record->bytes, .time_us = CALLER_BENCH_TIME,
                          .stored = stored};
    return evtest_kit_fold(&bench_kit, &event);
}

evtest_rc caller_bench_known_bytes(uint32_t person, const void *email, uint32_t email_bytes) {
    static caller_bench_record record;
    caller_bench_known_record(&record, person, email, email_bytes);
    return caller_bench_fold(CALLER_BENCH_KNOWN, &record, false);
}

evtest_rc caller_bench_known(uint32_t person, const char *email) {
    return caller_bench_known_bytes(person, email, (uint32_t)strlen(email));
}

evtest_rc caller_bench_gone(uint32_t person) {
    static caller_bench_record record;
    caller_bench_gone_record(&record, person);
    return caller_bench_fold(CALLER_BENCH_GONE, &record, false);
}

evtest_rc caller_bench_start(uint64_t starts) {
    return evtest_kit_start(&bench_kit, starts, CALLER_BENCH_TIME);
}

evtest_rc caller_bench_fold_started(uint64_t starts) {
    ev_started started = {.starts = starts};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started,
                          .time_us = CALLER_BENCH_TIME, .stored = true};
    return evtest_kit_fold(&bench_kit, &event);
}

void caller_bench_fold_directly(uint16_t row, const caller_bench_record *record, uint32_t head_bytes) {
    ev_head head = {.len = head_bytes, .seq = 1, .time_us = CALLER_BENCH_TIME};
    caller_module.selectors[0].folds[row].fold(&bench_state.state, &head, record->bytes);
}

static core_str_t entry_span(const caller_entry *entry) {
    return (core_str_t){entry->email, entry->email_bytes};
}

uint32_t caller_bench_find(core_str_t email) {
    const caller_emails *held = caller_bench_emails();
    if (held == NULL || email.len == 0u) return CALLER_BENCH_NOBODY;
    for (uint32_t index = 0; index < held->count && index < CALLER_EMAILS_CAP; index++) {
        if (caller_email_equal(entry_span(&held->entries[index]), email)) return held->entries[index].person;
    }
    return CALLER_BENCH_NOBODY;
}

uint32_t caller_bench_find_bytes(const void *email, uint32_t email_bytes) {
    return caller_bench_find((core_str_t){email, email_bytes});
}

uint32_t caller_bench_find_text(const char *email) {
    return caller_bench_find_bytes(email, (uint32_t)strlen(email));
}

bool caller_bench_holds(uint32_t person, const char *email) {
    return caller_bench_find_text(email) == person && person != CALLER_BENCH_NOBODY;
}

core_str_t caller_bench_email_of(uint32_t index) {
    const caller_emails *held = caller_bench_emails();
    if (held == NULL || index >= held->count || index >= CALLER_EMAILS_CAP) return (core_str_t){NULL, 0};
    return entry_span(&held->entries[index]);
}
