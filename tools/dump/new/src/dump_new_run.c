#include <string.h>

#include "tools/dump/new/dump_new.h"

static bool arguments_valid(const dump_new_config *config, const dump_new_report *report) {
    return config != NULL && report != NULL && config->application != NULL && config->memory != NULL &&
           config->files.ops != NULL && config->files.ops->read_at != NULL && config->file_name.ptr != NULL &&
           config->sink.line != NULL && config->work != NULL;
}

static evreplay_config replay_config(const dump_new_config *config) {
    evreplay_config replay;
    memset(&replay, 0, sizeof replay);
    replay.application = config->application;
    replay.files = config->files;
    replay.file_name = config->file_name;
    replay.guard = &config->work->guard;
    replay.tables = config->tables;
    replay.memory = config->memory;
    replay.memory_bytes = config->memory_bytes;
    replay.scratch = config->scratch;
    replay.scratch_bytes = config->scratch_bytes;
    replay.group_bytes = config->group_bytes;
    replay.window_bytes = config->window_bytes;
    replay.fold_only = true;
    return replay;
}

static void print_venue(dump_new_writer *writer) {
    if ((writer->families & DUMP_NEW_VENUE) == 0) return;
    dump_new_feedback(writer);
    dump_new_shifts(writer);
    dump_new_contracts(writer);
    dump_new_labour(writer);
    dump_new_money(writer);
}

static void print_notify(dump_new_writer *writer) {
    if ((writer->families & DUMP_NEW_NOTIFY) == 0) return;
    dump_new_notify(writer);
    dump_new_front_people(writer);
}

static void print_money(dump_new_writer *writer) {
    if ((writer->families & DUMP_NEW_MONEY) == 0) return;
    if (writer->money == NULL) {
        dump_new_fail(writer, DUMP_NEW_ARG);
        return;
    }
    writer->money(writer);
}

static void print_outside(dump_new_writer *writer) {
    if ((writer->families & DUMP_NEW_OUTSIDE) == 0) return;
    dump_new_viva(writer);
    dump_new_outside_venue(writer);
    dump_new_outside_money(writer);
}

dump_new_rc dump_new_print(dump_new_writer *writer, const ev_application *application, dump_new_report *report) {
    if (dump_new_classify(writer->replay, application, report) != DUMP_NEW_OK) return report->result;
    dump_new_calendar(writer);
    dump_new_people(writer);
    dump_new_reservations(writer);
    print_venue(writer);
    print_notify(writer);
    print_money(writer);
    print_outside(writer);
    dump_new_sync(writer);
    dump_new_starting_empty(writer, application);
    report->lines = writer->lines;
    report->result = dump_new_status(writer);
    return report->result;
}

dump_new_rc dump_new_run(const dump_new_config *config, dump_new_report *report) {
    evreplay_config replay;
    if (report == NULL) return DUMP_NEW_ARG;
    memset(report, 0, sizeof *report);
    report->result = DUMP_NEW_ARG;
    if (!arguments_valid(config, report)) return DUMP_NEW_ARG;
    replay = replay_config(config);
    config->work->guard.poisoned = false;
    if (evreplay_run(&config->work->replay, &replay, &report->replay) != EVREPLAY_SAME) {
        report->result = DUMP_NEW_REPLAY;
        return report->result;
    }
    dump_new_writer_init(&config->work->writer, &config->work->replay, config->sink);
    dump_new_families(&config->work->writer, config->families);
    config->work->writer.money = config->money;
    return dump_new_print(&config->work->writer, config->application, report);
}
