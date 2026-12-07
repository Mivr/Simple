#include <string.h>

#include "tools/dump/new/dump_new.h"

typedef struct printing {
    dump_new_writer *writer;
    const ev_application *application;
} printing;

typedef struct classifying {
    const evreplay *replay;
    dump_new_report *report;
} classifying;

static bool holds_initial(const dump_new_selector *selector, const unsigned char *state) {
    const unsigned char *initial = selector->instance->initial;
    uint32_t bytes = selector->declared->bytes;
    if (initial != NULL) return memcmp(state, initial + selector->declared->offset, bytes) == 0;
    for (uint32_t index = 0; index < bytes; index++) {
        if (state[index] != 0) return false;
    }
    return true;
}

static const void *state_of(const evreplay *replay, const dump_new_selector *selector, uint32_t *bytes) {
    uint16_t found = evreplay_selector(replay, selector->system, selector->qualified);
    *bytes = 0;
    if (found != selector->instance->first_selector + selector->position) return NULL;
    return evreplay_state(replay, selector->system, found, bytes);
}

static bool print_initial(void *context, const dump_new_selector *selector) {
    printing *printer = context;
    const dump_new_row *row = dump_new_row_of(selector->declared->name);
    uint32_t bytes = 0;
    const void *state = state_of(printer->writer->replay, selector, &bytes);
    if (row == NULL || row->kind != DUMP_NEW_STARTING_EMPTY) return dump_new_status(printer->writer) == DUMP_NEW_OK;
    if (state == NULL || bytes != selector->declared->bytes) return false;
    dump_new_begin(printer->writer, "initial");
    dump_new_string(printer->writer, "system", core_str_from_cstr(printer->application->systems[selector->system]->name));
    dump_new_string(printer->writer, "selector", core_str_from_cstr(selector->qualified));
    dump_new_unsigned(printer->writer, "bytes", selector->declared->bytes);
    dump_new_unsigned(printer->writer, "initial", holds_initial(selector, state) ? 1u : 0u);
    dump_new_end(printer->writer);
    return dump_new_status(printer->writer) == DUMP_NEW_OK;
}

void dump_new_starting_empty(dump_new_writer *writer, const ev_application *application) {
    printing printer = {writer, application};
    if (writer->failure != DUMP_NEW_OK) return;
    if (!dump_new_walk(writer->replay, application, print_initial, &printer)) dump_new_fail(writer, DUMP_NEW_SELECTOR);
}

static bool resolves(const evreplay *replay, const dump_new_selector *selector) {
    uint32_t bytes = 0;
    const void *state = state_of(replay, selector, &bytes);
    return state != NULL && bytes == selector->declared->bytes;
}

static bool classify_one(void *context, const dump_new_selector *selector) {
    classifying *check = context;
    check->report->system = selector->system;
    check->report->selector = selector->declared->name;
    if (dump_new_row_of(selector->declared->name) == NULL) {
        check->report->result = DUMP_NEW_UNCLASSIFIED;
        return false;
    }
    if (!resolves(check->replay, selector)) {
        check->report->result = DUMP_NEW_SELECTOR;
        return false;
    }
    return true;
}

dump_new_rc dump_new_classify(const evreplay *replay, const ev_application *application, dump_new_report *report) {
    classifying check = {replay, report};
    report->result = DUMP_NEW_OK;
    report->selector = NULL;
    if (dump_new_walk(replay, application, classify_one, &check)) return DUMP_NEW_OK;
    if (report->result == DUMP_NEW_OK) report->result = DUMP_NEW_SELECTOR;
    return report->result;
}
