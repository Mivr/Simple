#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "tools/parity/readsweep/src/readsweep_internal.h"

enum { DAY_TEXT = 16 };

void readsweep_args_start(readsweep_args *args, const char *head) {
    (void)core_buf_init(&args->text, args->room, sizeof args->room);
    core_buf_put_str(&args->text, core_str_from_cstr(head));
}

void readsweep_args_text(readsweep_args *args, const char *text) {
    core_buf_put_str(&args->text, core_str_from_cstr(text));
}

void readsweep_args_day(readsweep_args *args, int32_t day) {
    char text[DAY_TEXT];
    size_t length = eutime_day_to_text(day, text, sizeof text);
    core_buf_put_char(&args->text, '"');
    core_buf_put(&args->text, text, length);
    core_buf_put_char(&args->text, '"');
}

void readsweep_args_month(readsweep_args *args, int32_t month_first) {
    char text[DAY_TEXT];
    size_t length = eutime_month_to_text(month_first, text, sizeof text);
    core_buf_put_char(&args->text, '"');
    core_buf_put(&args->text, text, length);
    core_buf_put_char(&args->text, '"');
}

bool readsweep_send(readsweep_sink *sink, const char *form, readsweep_args *args, const char *tail) {
    readsweep_args_text(args, tail);
    if (core_buf_overflow(&args->text) || sink->failed) {
        sink->failed = true;
        return false;
    }
    if (!sink->emit(sink->context, form, core_buf_str(&args->text))) sink->failed = true;
    sink->calls++;
    return !sink->failed;
}
