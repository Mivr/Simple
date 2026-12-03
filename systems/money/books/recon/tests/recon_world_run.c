#include <string.h>

#include "systems/money/books/recon/src/recon_glue.h"
#include "systems/money/books/recon/tests/recon_world.h"

enum { NOTE_FILL = 'n', TEXT_BYTES = 256 };

static char filler[TEXT_BYTES];
static recon_draft empty_draft;
static const ev_head fold_head = {.len = 0, .kind = 0, .reserved = 0, .seq = 1, .cause = 0, .time_us = 0};

books_recon_member_added world_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = kind;
    member.ref = ref;
    member.person = WORLD_PERSON;
    member.amount_cents = amount;
    return member;
}

books_recon_member_added world_reason(uint32_t match, uint8_t reason, int64_t amount) {
    books_recon_member_added member = world_member(match, BOOKS_MEMBER_REASON, 0, amount);
    member.reason = reason;
    return member;
}

static core_str_t text_of(const char *text, uint8_t length) {
    core_str_t made = {filler, length};
    if (text != NULL) return core_str_from_cstr(text);
    memset(filler, NOTE_FILL, sizeof filler);
    return made;
}

recon_candidate world_candidate(const books_recon_member_added *member, const char *note) {
    recon_candidate candidate;
    memset(&candidate, 0, sizeof candidate);
    candidate.member = *member;
    candidate.note = text_of(note, member->note_len);
    candidate.seconds = WORLD_SECONDS;
    if (member->kind == BOOKS_MEMBER_LINE) candidate.line = world_line_facts(member->ref);
    return candidate;
}

void world_fold_member(const books_recon_member_added *member, const char *note) {
    core_str_t text = text_of(note, member->note_len);
    ev_bytes tail = {.bytes = (const unsigned char *)text.ptr, .len = (uint32_t)text.len};
    world_log_put(BOOKS_RECON_MEMBER_ADDED, member, sizeof *member, tail);
    recon_matches_on_member_added(world_book(), &fold_head, member, tail);
}

void world_fold_dissolved(const books_recon_dissolved *dissolved, const char *why) {
    core_str_t text = text_of(why, dissolved->reason_len);
    ev_bytes tail = {.bytes = (const unsigned char *)text.ptr, .len = (uint32_t)text.len};
    world_log_put(BOOKS_RECON_DISSOLVED, dissolved, sizeof *dissolved, tail);
    recon_matches_on_dissolved(world_book(), &fold_head, dissolved, tail);
}

void world_fold_text(uint32_t match, uint8_t field, const char *text) {
    books_recon_text_set event = {.match = match, .field = field, .reserved = 0, .text_bytes = (uint16_t)strlen(text)};
    ev_bytes tail = {.bytes = (const unsigned char *)text, .len = (uint32_t)strlen(text)};
    world_log_put(BOOKS_RECON_TEXT_SET, &event, sizeof event, tail);
    recon_matches_on_text_set(world_book(), &fold_head, &event, tail);
}

void world_fold_rejected(const books_recon_rejected *rejected) {
    ev_bytes none = {.bytes = NULL, .len = 0};
    world_log_put(BOOKS_RECON_REJECTED, rejected, sizeof *rejected, none);
    recon_matches_on_rejected(world_book(), &fold_head, rejected);
}

uint8_t world_add_note(const books_recon_member_added *member, const char *note) {
    recon_candidate candidate = world_candidate(member, note);
    books_recon_member_added fact;
    books_recon_rejected rejected;
    uint8_t problem = recon_member_check(world_reads(), &empty_draft, &candidate, &fact);
    if (problem == RECON_VALID) {
        world_fold_member(&fact, note);
        return WORLD_ACCEPTED;
    }
    rejected = recon_rejected_member(member, problem);
    world_fold_rejected(&rejected);
    return problem;
}

uint8_t world_add(const books_recon_member_added *member) {
    return world_add_note(member, NULL);
}

recon_dissolving world_dissolving(uint32_t match, const char *why) {
    recon_dissolving dissolving;
    memset(&dissolving, 0, sizeof dissolving);
    dissolving.dissolved.match = match;
    dissolving.dissolved.person = WORLD_PERSON;
    dissolving.dissolved.reason_len = (uint8_t)strlen(why);
    dissolving.reason = core_str_from_cstr(why);
    dissolving.seconds = WORLD_SECONDS;
    return dissolving;
}

uint8_t world_dissolve_as(const recon_dissolving *dissolving) {
    books_recon_rejected rejected;
    uint8_t problem = recon_dissolve_check(world_reads(), dissolving);
    if (problem == RECON_VALID) {
        world_fold_dissolved(&dissolving->dissolved, dissolving->reason.ptr);
        return WORLD_ACCEPTED;
    }
    rejected = recon_rejected_dissolve(dissolving->dissolved.match, problem);
    world_fold_rejected(&rejected);
    return problem;
}

uint8_t world_dissolve(uint32_t match, const char *why) {
    recon_dissolving dissolving = world_dissolving(match, why);
    return world_dissolve_as(&dissolving);
}
