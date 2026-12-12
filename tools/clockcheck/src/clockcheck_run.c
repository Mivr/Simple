#include <stddef.h>
#include <string.h>

#include "tools/clockcheck/src/clockcheck_internal.h"

static bool visit_survey(void *context, const rawfile_record *record) {
    clockcheck_work *work = context;
    clockcheck_event event;
    if (!clockcheck_classify(work, record, &event)) return true;
    return clockcheck_survey(work, &event);
}

static bool visit_feed(void *context, const rawfile_record *record) {
    clockcheck_work *work = context;
    clockcheck_event event;
    if (!clockcheck_classify(work, record, &event)) return true;
    return clockcheck_feed(work, &event);
}

static rawfile_rc read_file(const clockcheck_config *config, rawfile_visit_fn visit) {
    clockcheck_work *work = config->work;
    rawfile_open_args args;
    rawfile_opened opened;
    rawfile_rc result;
    memset(&args, 0, sizeof args);
    args.files = config->files;
    args.name = config->file_name;
    args.guard = &work->guard;
    args.read_only = true;
    args.buffer = config->buffer;
    args.buffer_bytes = config->buffer_bytes;
    args.visit = visit;
    args.context = work;
    result = rawfile_open(&work->file, &args, &opened);
    if (result == RAWFILE_OK) rawfile_close(&work->file);
    return result;
}

static clockcheck_rc unreadable(clockcheck_work *work, rawfile_rc result, clockcheck_report *report) {
    work->report.result = CLOCKCHECK_FILE;
    work->report.file = result;
    if (report != NULL) *report = work->report;
    return CLOCKCHECK_FILE;
}

clockcheck_rc clockcheck_run(const clockcheck_config *config, clockcheck_report *report) {
    rawfile_rc result;
    if (config == NULL || config->work == NULL) return CLOCKCHECK_ARG;
    if (!clockcheck_begin(config->work, config->application, config->sink, config->controlled)) return CLOCKCHECK_ARG;
    result = read_file(config, visit_survey);
    if (result != RAWFILE_OK) return unreadable(config->work, result, report);
    clockcheck_rewind(config->work);
    result = read_file(config, visit_feed);
    if (config->work->report.result != CLOCKCHECK_OK || result == RAWFILE_OK) return clockcheck_end(config->work, report);
    return unreadable(config->work, result, report);
}
