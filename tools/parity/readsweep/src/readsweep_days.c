#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "tools/parity/readsweep/src/readsweep_internal.h"

static const readsweep_call long_window[] = {
    {"money.list", "{\"from_date\":", "}"},
    {"cash.summary", "{\"from_date\":", "}"},
    {"bank.card_income", "{\"from_date\":", "}"},
    {"calendar.find", "{\"from_date\":", "}"},
    {"notifications.list", "{\"status\":\"all\",\"from_date\":", "}"},
};

static const readsweep_call short_window[] = {
    {"labour.coverage", "{\"from_date\":", "}"},
    {"shifts.list", "{\"from_date\":", "}"},
};

static const readsweep_call night[] = {
    {"money.get", "{\"date\":", "}"},
    {"cash.balance", "{\"date\":", "}"},
    {"reservations.list", "{\"date\":", ",\"include_cancelled\":true}"},
    {"bank.card_income", "{\"date\":", "}"},
};

static const readsweep_call month[] = {
    {"books.accounts", "{\"month\":", "}"},
    {"books.lines", "{\"month\":", ",\"status\":\"all\"}"},
    {"books.suggest", "{\"month\":", "}"},
    {"monthend.status", "{\"month\":", "}"},
    {"monthend.devices", "{\"month\":", "}"},
    {"monthend.fiscal", "{\"month\":", "}"},
    {"monthend.pnl", "{\"month\":", ",\"view\":\"both\"}"},
    {"labour.report", "{\"month\":", "}"},
    {"labour.export", "{\"month\":", ",\"part\":\"schedule\"}"},
    {"labour.export", "{\"month\":", ",\"part\":\"hours\"}"},
    {"monthend.export", "{\"month\":", ",\"part\":\"manifest\"}"},
    {"monthend.export", "{\"month\":", ",\"part\":\"files\"}"},
    {"monthend.export", "{\"month\":", ",\"part\":\"bank_lines\"}"},
    {"monthend.export", "{\"month\":", ",\"part\":\"fiscal\"}"},
    {"monthend.export", "{\"month\":", ",\"part\":\"purchases\"}"},
    {"monthend.export", "{\"month\":", ",\"part\":\"cash\"}"},
};

typedef struct call_table {
    const readsweep_call *calls;
    size_t count;
} call_table;

static const call_table long_table = {long_window, sizeof long_window / sizeof long_window[0]};
static const call_table short_table = {short_window, sizeof short_window / sizeof short_window[0]};
static const call_table night_table = {night, sizeof night / sizeof night[0]};
static const call_table month_table = {month, sizeof month / sizeof month[0]};

static bool send_window(readsweep_sink *sink, const call_table *table, readsweep_range window) {
    readsweep_args args;
    for (size_t index = 0; index < table->count; index++) {
        readsweep_args_start(&args, table->calls[index].head);
        readsweep_args_day(&args, window.first_day);
        readsweep_args_text(&args, ",\"to_date\":");
        readsweep_args_day(&args, window.last_day);
        if (!readsweep_send(sink, table->calls[index].form, &args, table->calls[index].tail)) return false;
    }
    return true;
}

static bool windows(readsweep_range range, readsweep_sink *sink, const call_table *table, int32_t days) {
    for (int32_t from = range.first_day; from <= range.last_day; from += days) {
        readsweep_range window = {from, from + days - 1 < range.last_day ? from + days - 1 : range.last_day};
        if (!send_window(sink, table, window)) return false;
    }
    return true;
}

static bool send_night(readsweep_sink *sink, int32_t day) {
    readsweep_args args;
    for (size_t index = 0; index < night_table.count; index++) {
        readsweep_args_start(&args, night_table.calls[index].head);
        readsweep_args_day(&args, day);
        if (!readsweep_send(sink, night_table.calls[index].form, &args, night_table.calls[index].tail)) return false;
    }
    return true;
}

static bool send_month(readsweep_sink *sink, int32_t first) {
    readsweep_args args;
    for (size_t index = 0; index < month_table.count; index++) {
        readsweep_args_start(&args, month_table.calls[index].head);
        readsweep_args_month(&args, first);
        if (!readsweep_send(sink, month_table.calls[index].form, &args, month_table.calls[index].tail)) return false;
    }
    return true;
}

static bool nights_and_months(readsweep_range range, readsweep_sink *sink) {
    for (int32_t day = range.first_day; day <= range.last_day; day++) {
        if (!send_night(sink, day)) return false;
    }
    for (int32_t first = eutime_month_first(range.first_day); first <= range.last_day; first = eutime_month_next(first)) {
        if (!send_month(sink, first)) return false;
    }
    return true;
}

bool readsweep_days(readsweep_range range, readsweep_sink *sink) {
    if (!windows(range, sink, &long_table, READSWEEP_WINDOW_LONG)) return false;
    if (!windows(range, sink, &short_table, READSWEEP_WINDOW_SHORT)) return false;
    return nights_and_months(range, sink);
}
