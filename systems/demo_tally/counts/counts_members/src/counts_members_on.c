#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_members/src/counts_members_glue.h"

void counts_members_known(ev_out *out, uint64_t conn, uint32_t person, core_str_t email) {
    caller_known known = {.conn = conn, .person = person, .email_bytes = (uint16_t)email.len};
    unsigned char *tail = counts_members_emit_caller_known(out, &known, (uint32_t)email.len);
    if (tail == NULL) return;
    memcpy(tail, email.ptr, email.len);
    ev_commit(out);
}

void counts_members_refuse(ev_out *out, uint64_t conn, core_str_t email, uint8_t reason) {
    caller_refused refused = {.conn = conn, .email_bytes = (uint16_t)email.len, .reason = reason};
    unsigned char *tail = counts_members_emit_caller_refused(out, &refused, (uint32_t)email.len);
    if (tail == NULL) return;
    if (email.len > 0u) memcpy(tail, email.ptr, email.len);
    ev_commit(out);
}

static void counts_members_answer(ev_out *out, const counts_members_book *book, uint64_t conn, core_str_t email) {
    uint32_t held;
    if (!counts_members_email_well_formed(email)) {
        counts_members_refuse(out, conn, email, CALLER_BAD_EMAIL);
        return;
    }
    held = counts_members_find(book, email);
    if (held != COUNTS_MEMBERS_NONE) {
        counts_members_known(out, conn, book->members[held].person, counts_members_held_email(&book->members[held]));
    } else if (book->count >= COUNTS_MEMBERS_MAX) {
        counts_members_refuse(out, conn, email, CALLER_FULL);
    } else {
        counts_members_known(out, conn, book->count + 1u, email);
    }
}

void counts_members_on_caller_ask(const ev_view *view, const ev_head *head, const caller_ask *event, ev_out *out) {
    const counts_members_book *book = counts_members_read_members(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    (void)head;
    if (book == NULL || tail_bytes != (uint32_t)event->email_bytes + event->name_bytes) return;
    counts_members_answer(out, book, event->conn, (core_str_t){(const char *)tail, event->email_bytes});
}

void counts_members_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const counts_members_book *book = counts_members_read_members(view);
    uint32_t count;
    (void)head;
    (void)event;
    if (book == NULL) return;
    count = counts_members_held_count(book);
    for (uint32_t index = 0; index < count; index++) {
        if (!counts_members_held(&book->members[index])) continue;
        counts_members_known(out, 0, book->members[index].person, counts_members_held_email(&book->members[index]));
    }
}
