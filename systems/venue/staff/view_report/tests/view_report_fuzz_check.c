#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/tests/view_report_fuzz.h"

enum { DAY_MIN = 10957, DAY_MAX = 47481, NIGHTS_MAX = 31, MONTHS_MAX = 4 };

static const char k_broken[] = "the labour tools are not available.\n";

static bool day_ok(int32_t day) {
    return day >= DAY_MIN && day <= DAY_MAX;
}

static bool report_range_ok(int32_t from, int32_t last) {
    int32_t month = from;
    int counted = 1;
    if (from == 0 && last == 0) return true;
    if (!day_ok(from) || !day_ok(last) || eutime_month_first(from) != from) return false;
    if (eutime_month_next(eutime_month_first(last)) - 1 != last || last < from) return false;
    while (month < eutime_month_first(last) && counted <= MONTHS_MAX) {
        month = eutime_month_next(month);
        counted++;
    }
    return counted <= MONTHS_MAX;
}

static bool nights_ok(int32_t from, int32_t last) {
    if (from == 0 && last == 0) return true;
    if (last == 0) last = from;
    return day_ok(from) && day_ok(last) && last >= from && last - from < NIGHTS_MAX;
}

static bool masked_holds(const vf_case *current, core_str_t shown) {
    if (shown.len != current->tail_bytes + 1u || shown.ptr[shown.len - 1u] != '\n') return false;
    for (uint32_t index = 0; index < current->tail_bytes; index++) {
        unsigned char byte = current->tail[index];
        char want = byte < 0x20 || byte == 0x7F ? '?' : (char)byte;
        if (shown.ptr[index] != want) return false;
    }
    return true;
}

static bool broken_holds(core_str_t shown, bool is_error) {
    return is_error && shown.len == strlen(k_broken) && memcmp(shown.ptr, k_broken, shown.len) == 0;
}

static bool read_holds(const vf_case *current, core_str_t shown, bool is_error) {
    const staff_answered_report *answered = &current->answered;
    bool report = answered->call.ticket.tool == STAFF_TOOL_GET_LABOUR_REPORT;
    bool valid = report ? report_range_ok(answered->from_day, answered->to_day) : nights_ok(answered->from_day, answered->to_day);
    const char *prefix = report ? "Labour report " : (answered->to_day == 0 && answered->from_day != 0 ? "Night " : "Coverage ");
    if (!valid) return broken_holds(shown, is_error);
    return !is_error && shown.len > strlen(prefix) && memcmp(shown.ptr, prefix, strlen(prefix)) == 0 && shown.ptr[shown.len - 1u] == '\n';
}

bool vf_text_holds(const vf_case *current, core_str_t shown, bool is_error) {
    const staff_answered_report *answered = &current->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool ours = tool == STAFF_TOOL_GET_LABOUR_REPORT || tool == STAFF_TOOL_GET_STAFF_COVERAGE;
    if (!current->agree || !ours || answered->outcome > STAFF_OUTCOME_BAD_ARGUMENTS) return broken_holds(shown, is_error);
    if (answered->outcome == STAFF_OUTCOME_BAD_ARGUMENTS) {
        if (current->tail_bytes == 0u) return broken_holds(shown, is_error);
        return is_error && masked_holds(current, shown);
    }
    if (answered->outcome != STAFF_OUTCOME_READ) return broken_holds(shown, is_error);
    return read_holds(current, shown, is_error);
}
