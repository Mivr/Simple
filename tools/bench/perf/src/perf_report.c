#include "tools/bench/perf/perf.h"

static void put_word(core_buf_t *out, const char *word, uint64_t value) {
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(word));
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, value);
}

static void put_counts(core_buf_t *out, const char *part, const perf_counts *counts) {
    core_buf_put_str(out, core_str_from_cstr(part));
    put_word(out, "fsyncs", counts->fsyncs);
    put_word(out, "writes", counts->writes);
    put_word(out, "written", counts->written);
    core_buf_put_char(out, '\n');
}

void perf_drive_print(const perf_drive_report *report, core_buf_t *out) {
    if (report == NULL || out == NULL) {
        return;
    }
    core_buf_put_str(out, core_str_from_cstr("drive"));
    put_word(out, "calls", report->calls);
    put_word(out, "errors", report->errors);
    put_word(out, "ticks", report->ticks);
    put_word(out, "turns", report->turns);
    put_word(out, "sim_ms", report->sim_ms);
    core_buf_put_char(out, '\n');
    put_counts(out, "start", &report->start);
    put_counts(out, "calls", &report->calls_counts);
    put_counts(out, "ticks", &report->ticks_counts);
}

const char *perf_rc_text(perf_rc result) {
    static const char *const texts[] = {"ok",
                                        "a null argument or an empty case",
                                        "the host did not start",
                                        "a step other than a call or ticks, or ticks that did not settle",
                                        "a request could not be built",
                                        "a call was not answered",
                                        "the host did not stop"};
    size_t index = (size_t)result;
    return index < sizeof texts / sizeof texts[0] ? texts[index] : "unknown result";
}
