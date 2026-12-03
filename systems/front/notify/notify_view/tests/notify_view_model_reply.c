#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/front/notify/notify_view/tests/notify_view_model.h"

enum { MODEL_NO_UPPER = INT32_MAX };

static void put_header_noun(model_text *out, uint8_t show, size_t matched) {
    if (show == NOTIFY_SHOW_OPEN) model_put_counted(out, matched, "open notification", "open notifications");
    else if (show == NOTIFY_SHOW_DONE) model_put_counted(out, matched, "done notification", "done notifications");
    else model_put_counted(out, matched, "notification", "notifications");
}

static void put_header(model_text *out, const notify_answered *answered, size_t matched) {
    bool from_given = answered->from_day != 0;
    bool to_given = answered->to_day != MODEL_NO_UPPER;
    put_header_noun(out, answered->show, matched);
    if (from_given) {
        model_put_text(out, to_given ? " raised " : " raised from ");
        model_put_date(out, answered->from_day);
    }
    if (to_given) {
        model_put_text(out, from_given ? " to " : " raised up to ");
        model_put_date(out, answered->to_day);
    }
    model_put_text(out, matched == 0 ? ".\n" : ", newest first.\n");
}

static bool below_tenth(uint64_t room, uint64_t capacity) {
    return room * 100u < capacity * 10u;
}

static void put_warnings(const model_case *current, model_text *out) {
    const alerts_list *list = current->list;
    uint64_t free_slots = list->n_records >= NOTIFY_CAP ? 0u : NOTIFY_CAP - list->n_records;
    uint64_t room = list->note_used >= ALERTS_NOTE_POOL ? 0u : ALERTS_NOTE_POOL - list->note_used;
    if (free_slots == 0) {
        model_put_text(out, "Warning: the notification list is full (2048); new notifications are not recorded.\n");
    } else if (below_tenth(free_slots, NOTIFY_CAP)) {
        model_put_text(out, "Warning: room for ");
        model_put_counted(out, free_slots, "more notification", "more notifications");
        model_put_text(out, "; when the list is full, new ones are not recorded.\n");
    }
    if (!below_tenth(room, ALERTS_NOTE_POOL)) return;
    model_put_text(out, "Warning: room for ");
    model_put_counted(out, room, "more byte of notes.", "more bytes of notes.");
    model_put_text(out, "\n");
}

static bool matches(const alerts_record *record, const notify_answered *answered) {
    int32_t day;
    if ((answered->show & record->state) == 0u) return false;
    day = eutime_local_day(record->raised_utc, MODEL_OFFSET);
    return day >= answered->from_day && day <= answered->to_day;
}

static size_t collect(const model_case *current, uint32_t *ids) {
    uint32_t last = current->list->n_records < NOTIFY_CAP ? current->list->n_records : NOTIFY_CAP;
    size_t count = 0;
    for (uint32_t notification = last; notification >= 1u; notification--) {
        if (matches(&current->list->records[notification - 1u], current->answered)) ids[count++] = notification;
    }
    return count;
}

static size_t put_lines(const model_case *current, model_text *out, const uint32_t *ids, size_t count) {
    static model_text warnings;
    size_t limit;
    size_t shown = 0;
    size_t first = current->answered->offset;
    warnings.length = 0;
    put_warnings(current, &warnings);
    limit = MODEL_BUDGET - MODEL_RESERVE - warnings.length;
    for (size_t place = first; place < count; place++) {
        size_t mark = out->length;
        model_put_line(current, out, ids[place]);
        if (out->length > limit) {
            out->length = mark;
            break;
        }
        shown++;
    }
    return shown;
}

void model_list(const model_case *current, model_text *out) {
    static uint32_t ids[NOTIFY_CAP];
    size_t count = collect(current, ids);
    size_t first = current->answered->offset;
    size_t shown;
    put_header(out, current->answered, count);
    shown = put_lines(current, out, ids, count);
    if (first + shown < count) {
        model_put_counted(out, count - first - shown, "more notification not shown", "more notifications not shown");
        model_put_text(out, "; call again with offset ");
        model_put_number(out, first + shown);
        model_put_text(out, " to see them.\n");
    }
    put_warnings(current, out);
}
