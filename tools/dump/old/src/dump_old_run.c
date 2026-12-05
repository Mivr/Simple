#include <string.h>

#include "systems/club/root/app/src/registry.h"
#include "tools/dump/old/dump_old.h"

static ports_kfs_err_t keep_the_length(void *context, core_str_t name, uint64_t size) {
    (void)context;
    (void)name;
    (void)size;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t refuse_append(void *context, core_str_t name, const void *bytes, size_t count) {
    (void)context;
    (void)name;
    (void)bytes;
    (void)count;
    return PORTS_KFS_E_IO;
}

static ports_kfs_err_t refuse_remove(void *context, core_str_t name) {
    (void)context;
    (void)name;
    return PORTS_KFS_E_IO;
}

static const void *hub_slice_of(const void *context, uint8_t slice, size_t *bytes) {
    *bytes = hub_slice_bytes(context, slice);
    return hub_slice(context, slice);
}

static bool replay_one(void *context, const ev_t *event) {
    return hub_replay(context, event) == HUB_OK;
}

static bool arguments_valid(const dump_old_config *config, const dump_old_report *report) {
    return config != NULL && report != NULL && config->hub != NULL && config->memory != NULL &&
           config->files.ops != NULL && config->files.ops->read_at != NULL && config->files.ops->truncate != NULL &&
           config->files.ops->replace != NULL && config->sink.line != NULL && config->writer != NULL;
}

static bool log_found(ports_kfs_t files, dump_old_report *report) {
    size_t read = 0;
    report->files = files.ops->read_at(files.ctx, app_log_name(), 0, NULL, 0, &read);
    return report->files == PORTS_KFS_OK;
}

static dump_old_rc replay_log(const dump_old_config *config, dump_old_report *report) {
    ports_kfs_ops_t operations = *config->files.ops;
    ports_kfs_t files = {&operations, config->files.ctx};
    dlog_t log;
    operations.truncate = keep_the_length;
    operations.append_sync = refuse_append;
    operations.remove = refuse_remove;
    report->log = dlog_open(&log, files, app_log_name(), 1, config->writer->buffer, sizeof config->writer->buffer, replay_one,
                            config->hub, &report->events, &report->torn_bytes);
    return report->log == DLOG_OK ? DUMP_OLD_OK : DUMP_OLD_OPEN;
}

static dump_old_rc open_old_log(const dump_old_config *config, dump_old_report *report) {
    hub_report_t composed;
    if (!log_found(config->files, report)) return DUMP_OLD_OPEN;
    report->hub = hub_open(config->hub, app_modules, app_n_modules, config->memory, config->memory_bytes, &composed);
    if (report->hub != HUB_OK) return DUMP_OLD_OPEN;
    return replay_log(config, report);
}

size_t dump_old_memory_bytes(void) {
    return hub_memory_bytes(app_modules, app_n_modules);
}

dump_old_rc dump_old_print(dump_old_writer *writer, dump_old_report *report) {
    for (size_t index = 0; index < dump_old_printer_count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        if (dump_old_printers[index].family != DUMP_OLD_PHASE3 && (dump_old_printers[index].family & writer->families) == 0) continue;
        dump_old_printers[index].print(writer);
        if (dump_old_status(writer) != DUMP_OLD_OK) report->printer = dump_old_printers[index].name;
    }
    report->lines = writer->lines;
    return dump_old_status(writer);
}

static void prepare_writer(const dump_old_config *config, const dump_old_slices *slices) {
    unsigned families = config->writer->families;
    dump_old_writer_init(config->writer, slices, config->sink);
    dump_old_families(config->writer, families);
}

dump_old_rc dump_old_run(const dump_old_config *config, dump_old_report *report) {
    dump_old_slices slices;
    dump_old_rc result;
    if (report == NULL) return DUMP_OLD_ARG;
    memset(report, 0, sizeof *report);
    if (!arguments_valid(config, report)) {
        report->result = DUMP_OLD_ARG;
        return DUMP_OLD_ARG;
    }
    result = open_old_log(config, report);
    if (result == DUMP_OLD_OK) {
        slices = (dump_old_slices){config->hub, hub_slice_of};
        prepare_writer(config, &slices);
        result = dump_old_print(config->writer, report);
    }
    report->result = result;
    return result;
}
