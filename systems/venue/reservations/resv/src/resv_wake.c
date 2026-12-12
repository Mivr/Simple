#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

const resv_entry *resv_next_incomplete(const resv_book *book, uint32_t after) {
    const resv_entry *best = NULL;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state != RESV_ENTRY_WAITING || entry->request.change <= after) continue;
        if (best != NULL && entry->request.change >= best->request.change) continue;
        if (!resv_texts_complete(book, entry)) best = entry;
    }
    return best;
}

clockwake_need resv_need_of(bool owed) {
    clockwake_need need = {.seconds = owed ? 1u : 0u, .data_time = false};
    return need;
}

void resv_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const resv_book *book = resv_read_book(view);
    (void)head;
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_start(out, RESERVATIONS_CLOCK_WAKE, resv_need_of(resv_next_incomplete(book, 0) != NULL));
}

void resv_on_requested(const ev_view *view, const ev_head *head, const reservations_requested *event, ev_out *out) {
    const resv_book *book = resv_read_book(view);
    (void)head;
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_step(out, RESERVATIONS_CLOCK_WAKE, resv_need_of(true), book->wake_s);
}

void resv_book_on_clock_tick(resv_book *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void resv_book_on_started(resv_book *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void resv_book_on_clock_wake(resv_book *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
