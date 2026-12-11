#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/parity/readsweep/src/readsweep_internal.h"

static const readsweep_call fixed[] = {
    {"people.list", "{}", ""},
    {"people.list", "{\"include_removed\":true}", ""},
    {"calendar.series", "{}", ""},
    {"calendar.upcoming", "{\"limit\":50}", ""},
    {"pos.list_categories", "{}", ""},
    {"pos.list_products", "{\"include_retired\":true}", ""},
    {"pos.check_changes", "{}", ""},
    {"shifts.list_positions", "{}", ""},
    {"shifts.list_defaults", "{}", ""},
    {"shifts.mine", "{}", ""},
    {"labour.contracts", "{}", ""},
    {"bank.wallet", "{\"include_archived\":true}", ""},
    {"invoices.list_files", "{\"include_unreadable\":true}", ""},
    {"cash.list", "{}", ""},
    {"cash.counts", "{}", ""},
    {"cash.balance", "{}", ""},
    {"sync.status", "{}", ""},
    {"feedback.list", "{}", ""},
};

static const char *const notification_states[] = {"open", "done", "all"};
static const char *const request_states[] = {"open", "paid", "cancelled", "all"};
static const char *const invoice_states[] = {"unpaid", "paid", "all", "problems"};
static const char *const feedback_states[] = {"open", "idea", "reported", "accepted", "in_progress", "fixed", "declined", "withdrawn"};

static bool send_states(readsweep_sink *sink, const char *form, const char *const *states, size_t count) {
    readsweep_args args;
    for (size_t index = 0; index < count; index++) {
        readsweep_args_start(&args, "{\"status\":\"");
        readsweep_args_text(&args, states[index]);
        if (!readsweep_send(sink, form, &args, "\"}")) return false;
    }
    return true;
}

static bool send_fixed(readsweep_sink *sink) {
    readsweep_args args;
    for (size_t index = 0; index < sizeof fixed / sizeof fixed[0]; index++) {
        readsweep_args_start(&args, fixed[index].head);
        if (!readsweep_send(sink, fixed[index].form, &args, fixed[index].tail)) return false;
    }
    return true;
}

bool readsweep_fixed(readsweep_sink *sink) {
    if (!send_fixed(sink)) return false;
    if (!send_states(sink, "notifications.list", notification_states, sizeof notification_states / sizeof notification_states[0])) return false;
    if (!send_states(sink, "bank.list_requests", request_states, sizeof request_states / sizeof request_states[0])) return false;
    if (!send_states(sink, "invoices.list", invoice_states, sizeof invoice_states / sizeof invoice_states[0])) return false;
    return send_states(sink, "feedback.list", feedback_states, sizeof feedback_states / sizeof feedback_states[0]);
}
