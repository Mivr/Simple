#include <string.h>

#include "systems/venue/feedback/feedback_view/tests/feedback_view_model.h"

static const char *const filter_names[] = {"any", "open", "idea", "reported", "accepted", "confirmed", "planned",
                                           "in_progress", "implemented", "fixed", "declined", "duplicate", "withdrawn"};
static const uint8_t filter_status[] = {0, 0, 1, 1, 2, 2, 3, 4, 5, 5, 6, 7, 8};

const char *model_filter_name(uint8_t word) {
    return filter_names[word];
}

static bool matches(const model_case *current, const requests_entry *entry) {
    const feedback_answered *answered = current->answered;
    uint8_t word = answered->word;
    if (answered->mine != 0 && entry->author != answered->call.ticket.person) return false;
    if (answered->kind != 0 && entry->kind != answered->kind) return false;
    if (word == 1) return entry->status >= 1 && entry->status <= 4;
    return filter_status[word] == 0 || entry->status == filter_status[word];
}

static bool before(const requests_book *book, uint32_t left, uint32_t right) {
    int64_t one = book->request[left - 1u].changed_utc;
    int64_t two = book->request[right - 1u].changed_utc;
    return one > two || (one == two && left > right);
}

void model_collect(const model_case *current, model_ids *ids) {
    uint32_t known = current->book->n_requests < FEEDBACK_CAP ? current->book->n_requests : FEEDBACK_CAP;
    ids->count = 0;
    for (uint32_t request = 1; request <= known; request++) {
        size_t place = ids->count;
        if (!matches(current, &current->book->request[request - 1u])) continue;
        ids->request[ids->count++] = request;
        while (place > 0 && before(current->book, ids->request[place], ids->request[place - 1u])) {
            uint32_t held = ids->request[place];
            ids->request[place] = ids->request[place - 1u];
            ids->request[place - 1u] = held;
            place--;
        }
    }
}

static void put_first(const model_case *current, model_text *out, const model_ids *ids, size_t shown) {
    const feedback_answered *answered = current->answered;
    model_put_counted(out, ids->count, "request matches", "requests match");
    model_put_text(out, " status=");
    model_put_text(out, filter_names[answered->word]);
    model_put_text(out, " kind=");
    model_put_text(out, answered->kind == 0 ? "any" : answered->kind == FEEDBACK_KIND_BUG ? "bug" : "feature");
    model_put_text(out, answered->mine != 0 ? " author=you" : " author=anyone");
    if (shown == 0) {
        model_put_text(out, ".\n");
        return;
    }
    model_put_text(out, "; showing ");
    feedback_view_model_put_number(out, (uint64_t)answered->position + 1u);
    model_put_text(out, "-");
    feedback_view_model_put_number(out, (uint64_t)answered->position + shown);
    model_put_text(out, ", latest status change first.\n");
}

void model_list(const model_case *current, model_text *out) {
    static model_ids ids;
    size_t first = current->answered->position;
    size_t shown = 0;
    uint64_t next;
    model_collect(current, &ids);
    if (first < ids.count) shown = ids.count - first < MODEL_PAGE ? ids.count - first : MODEL_PAGE;
    put_first(current, out, &ids, shown);
    for (size_t place = 0; place < shown; place++) model_put_line(current, out, ids.request[first + place]);
    next = (uint64_t)first + shown;
    if (shown == 0 || next >= ids.count) return;
    model_put_counted(out, ids.count - next, "more request", "more requests");
    model_put_text(out, " not shown; call list_requests with offset ");
    feedback_view_model_put_number(out, next);
    model_put_text(out, ids.count - next == 1 ? " and the same filters to see it.\n" : " and the same filters to see them.\n");
}
