#include <string.h>

#include "systems/money/books/planner/tests/planner_world.h"

enum { CALLS_BYTES = 1024 };

static _Alignas(8) unsigned char request[CALLS_BYTES];

static uint32_t calls_person = SCENE_PERSON;

void direct_person(uint32_t person) {
    calls_person = person;
}

call_request direct_call(void) {
    call_request call;
    memset(&call, 0, sizeof call);
    call.ticket.conn = 41;
    call.ticket.person = calls_person;
    call.ticket.tool = SCENE_TOOL;
    call.ticket.caller = CALL_CALLER_PERSON;
    call.starts = 3;
    call.address.system = SCENE_SYSTEM;
    call.address.slot = SCENE_SLOT;
    return call;
}

const books_answered *direct_apply(const char *month_first, uint8_t account) {
    books_apply_suggestions event;
    memset(&event, 0, sizeof event);
    event.call = direct_call();
    event.month_day = scene_day(month_first);
    event.account = account;
    (void)direct_handle(BOOKS_APPLY_SUGGESTIONS, &event, sizeof event);
    return direct_answer();
}

static void calls_why(books_match *event, const scene_why *why) {
    size_t note = why->note == NULL ? 0 : strlen(why->note);
    event->reason = why->reason;
    event->undocumented = why->undocumented;
    event->each = why->each;
    event->night = why->night;
    event->payee = why->payee;
    event->reason_cents = why->reason_cents;
    event->reason_cents_given = why->reason_cents_given;
    event->note_len = (uint8_t)(note < BOOKS_NOTE_MAX ? note : BOOKS_NOTE_MAX);
    if (note > 0) memcpy(event->note, why->note, event->note_len);
}

const books_answered *direct_match(const books_match_member *members, uint32_t count, const scene_why *why) {
    books_match event;
    uint32_t tail = count * (uint32_t)sizeof *members;
    memset(&event, 0, sizeof event);
    event.call = direct_call();
    event.member_count = (uint8_t)count;
    calls_why(&event, why);
    if (sizeof event + tail > sizeof request) return direct_answer();
    memcpy(request, &event, sizeof event);
    if (tail > 0) memcpy(request + sizeof event, members, tail);
    (void)direct_handle(BOOKS_MATCH, request, (uint32_t)sizeof event + tail);
    return direct_answer();
}

const books_answered *direct_unmatch(uint32_t match, const char *why) {
    books_unmatch event;
    size_t length = why == NULL ? 0 : strlen(why);
    memset(&event, 0, sizeof event);
    event.call = direct_call();
    event.match = match;
    event.why_len = (uint16_t)length;
    if (sizeof event + length > sizeof request) return direct_answer();
    memcpy(request, &event, sizeof event);
    if (length > 0) memcpy(request + sizeof event, why, length);
    (void)direct_handle(BOOKS_UNMATCH, request, (uint32_t)(sizeof event + length));
    return direct_answer();
}

const books_answered *direct_void(uint8_t what, uint32_t target, uint8_t reason) {
    books_void event;
    memset(&event, 0, sizeof event);
    event.call = direct_call();
    event.what = what;
    event.target = target;
    event.reason = reason;
    (void)direct_handle(BOOKS_VOID, &event, sizeof event);
    return direct_answer();
}

books_match_member scene_member(uint8_t kind, uint32_t ref) {
    books_match_member member;
    memset(&member, 0, sizeof member);
    member.kind = kind;
    member.ref = ref;
    return member;
}

books_match_member scene_given(uint8_t kind, uint32_t ref, int64_t cents) {
    books_match_member member = scene_member(kind, ref);
    member.amount_cents = cents;
    member.amount_given = 1;
    return member;
}

scene_why scene_reason(uint8_t reason) {
    scene_why why;
    memset(&why, 0, sizeof why);
    why.reason = reason;
    return why;
}

uint8_t direct_note_of(uint32_t member) {
    uint8_t note = 0xFF, code = 0xFF;
    if (!planner_note_line(direct_answer_text(), member, &note, &code)) return 0xFF;
    return note;
}

uint8_t direct_code_of(uint32_t member) {
    uint8_t note = 0xFF, code = 0xFF;
    if (!planner_note_line(direct_answer_text(), member, &note, &code)) return 0xFF;
    return code;
}

planner_outcome direct_applied(uint32_t index, uint32_t *item_word) {
    uint32_t outcome_word = 0;
    planner_outcome outcome;
    *item_word = 0;
    memset(&outcome, 0xFF, sizeof outcome);
    if (!planner_apply_line(direct_answer_text(), index, item_word, &outcome_word)) return outcome;
    return planner_outcome_of(outcome_word);
}
