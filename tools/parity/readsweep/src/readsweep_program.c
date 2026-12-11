#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "tools/parity/readsweep/readsweep.h"
#include "tools/parity/readsweep/readsweep_program.h"
#include "tools/parity/readsweep/src/readsweep_files.h"

typedef struct case_writer {
    const char *directory;
    const char *credential;
    uint64_t start_s;
    uint32_t files;
    uint32_t in_case;
    bool failed;
    core_buf_t text;
} case_writer;

static char dump_room[READSWEEP_DUMP_BYTES];
static char case_room[READSWEEP_CASE_BYTES];
static readsweep_ids found_ids;
static char path_room[READSWEEP_PATH_BYTES];

static bool flush_case(case_writer *writer) {

    core_buf_t name;
    if (writer->in_case == 0) return true;
    (void)core_buf_init(&name, path_room, sizeof path_room);
    core_buf_put_str(&name, core_str_from_cstr(writer->directory));
    core_buf_put_str(&name, core_str_from_cstr("/readsweep-"));
    core_buf_put_u64(&name, 1000u + writer->files);
    core_buf_put_str(&name, core_str_from_cstr(".case"));
    writer->in_case = 0;
    if (core_buf_overflow(&name) || core_buf_overflow(&writer->text)) return false;
    return readsweep_files_write(core_buf_cstr(&name), core_buf_str(&writer->text));
}

static void open_case(case_writer *writer) {
    writer->files++;
    (void)core_buf_init(&writer->text, case_room, sizeof case_room);
    core_buf_put_str(&writer->text, core_str_from_cstr("case readsweep-"));
    core_buf_put_u64(&writer->text, writer->files);
    core_buf_put_str(&writer->text, core_str_from_cstr("\nat "));
    core_buf_put_u64(&writer->text, writer->start_s + writer->files);
    core_buf_put_char(&writer->text, '\n');
    if (writer->files == 1u) core_buf_put_str(&writer->text, core_str_from_cstr("tools/list\ninitialize\n"));
}

static bool emit_call(void *context, const char *form, core_str_t arguments) {
    case_writer *writer = context;
    if (writer->in_case == 0) open_case(writer);
    core_buf_put_str(&writer->text, core_str_from_cstr("call "));
    core_buf_put_str(&writer->text, core_str_from_cstr(writer->credential));
    core_buf_put_char(&writer->text, ' ');
    core_buf_put_str(&writer->text, core_str_from_cstr(form));
    core_buf_put_char(&writer->text, ' ');
    core_buf_put_str(&writer->text, arguments);
    core_buf_put_char(&writer->text, '\n');
    writer->in_case++;
    if (writer->in_case < READSWEEP_CASE_CALLS) return !core_buf_overflow(&writer->text);
    return flush_case(writer);
}

static bool parse_number(const char *text, uint64_t *value) {
    *value = 0;
    if (text[0] == 0 || strlen(text) > 12u) return false;
    for (size_t index = 0; text[index] != 0; index++) {
        if (text[index] < '0' || text[index] > '9') return false;
        *value = *value * 10u + (uint64_t)(text[index] - '0');
    }
    return true;
}

static readsweep_exit say(core_buf_t *report, const char *text, readsweep_exit code) {
    core_buf_put_str(report, core_str_from_cstr(text));
    return code;
}

static bool read_range(char **arguments, readsweep_range *range, uint64_t *start_s) {
    if (!eutime_day_from_text(core_str_from_cstr(arguments[2]), &range->first_day)) return false;
    if (!eutime_day_from_text(core_str_from_cstr(arguments[3]), &range->last_day)) return false;
    return range->first_day <= range->last_day && parse_number(arguments[4], start_s);
}

static uint64_t dropped_ids(void) {
    uint64_t dropped = 0;
    for (int kind = 0; kind < READSWEEP_KINDS; kind++) dropped += found_ids.lists[kind].dropped;
    return dropped;
}

static void tell(core_buf_t *report, const case_writer *writer, readsweep_sink *sink) {
    core_buf_put_str(report, core_str_from_cstr("calls "));
    core_buf_put_u64(report, sink->calls);
    core_buf_put_str(report, core_str_from_cstr(", case files "));
    core_buf_put_u64(report, writer->files);
    for (int kind = 0; kind < READSWEEP_KINDS; kind++) {
        core_buf_put_str(report, core_str_from_cstr(kind == 0 ? "; ids " : " "));
        core_buf_put_u64(report, found_ids.lists[kind].count);
    }
    core_buf_put_str(report, core_str_from_cstr("; dropped "));
    core_buf_put_u64(report, dropped_ids());
    core_buf_put_char(report, '\n');
}

readsweep_exit readsweep_program(int count, char **arguments, core_buf_t *report) {
    case_writer writer = {NULL, NULL, 0, 0, 0, false, {0}};
    readsweep_sink sink = {emit_call, &writer, 0, false};
    readsweep_range range;
    size_t length = 0;
    if (count != 7 || !read_range(arguments, &range, &writer.start_s)) {
        return say(report, "usage: parity_readsweep <old dump> <first day> <last day> <at seconds> <credential> <directory>\n", READSWEEP_EXIT_USAGE);
    }
    if (!readsweep_files_read(arguments[1], dump_room, sizeof dump_room, &length)) return say(report, "the dump could not be read\n", READSWEEP_EXIT_USAGE);
    writer.credential = arguments[5];
    writer.directory = arguments[6];
    readsweep_reset(&found_ids);
    readsweep_collect(&found_ids, (core_str_t){dump_room, length});
    if (!readsweep_plan(&found_ids, range, &sink) || !flush_case(&writer)) return say(report, "a case could not be written\n", READSWEEP_EXIT_FAIL);
    tell(report, &writer, &sink);
    return READSWEEP_EXIT_OK;
}
