#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/planner/tests/planner_fuzz.h"

enum { STORED_TEXT = 255, STORED_KINDS = 7, WILD_MEMBERS = 34, WILD_SMALL = 8 };

static _Alignas(8) unsigned char stored_bytes[1024];
static _Alignas(8) unsigned char wild_bytes[2048];

static uint32_t stored_ref(fuzz_cursor *cursor) {
    uint8_t pick = planner_fuzz_byte(cursor);
    if (pick < 192u) return pick % WILD_SMALL + 1u;
    if (pick < 224u) return fuzz_word(cursor);
    return pick % 2u == 0u ? BOOKS_MATCHES_MAX : UINT32_MAX;
}

static uint32_t stored_text(fuzz_cursor *cursor, size_t fixed) {
    uint32_t length = planner_fuzz_byte(cursor) % 4u == 0u ? planner_fuzz_byte(cursor) : 0u;
    for (uint32_t index = 0; index < length; index++) stored_bytes[fixed + index] = planner_fuzz_byte(cursor);
    return length;
}

static void stored_member(fuzz_cursor *cursor) {
    books_recon_member_added member;
    memset(&member, 0, sizeof member);
    member.match = stored_ref(cursor);
    member.kind = planner_fuzz_byte(cursor) % 7u;
    member.reason = planner_fuzz_byte(cursor) % 16u;
    member.ref = stored_ref(cursor);
    member.person = planner_fuzz_byte(cursor) % 3u;
    member.night = fuzz_extreme_day(cursor);
    member.amount_cents = fuzz_cents(cursor);
    member.note_len = (uint8_t)stored_text(cursor, sizeof member);
    memcpy(stored_bytes, &member, sizeof member);
    (void)planner_scene_fold(BOOKS_RECON_MEMBER_ADDED, stored_bytes, (uint32_t)sizeof member + member.note_len);
}

static void stored_dissolved(fuzz_cursor *cursor) {
    books_recon_dissolved dissolved;
    memset(&dissolved, 0, sizeof dissolved);
    dissolved.match = stored_ref(cursor);
    dissolved.person = fuzz_word(cursor);
    dissolved.reason_len = (uint8_t)stored_text(cursor, sizeof dissolved);
    memcpy(stored_bytes, &dissolved, sizeof dissolved);
    (void)planner_scene_fold(BOOKS_RECON_DISSOLVED, stored_bytes, (uint32_t)sizeof dissolved + dissolved.reason_len);
}

static void stored_voided(fuzz_cursor *cursor) {
    books_bankbook_voided voided;
    books_monthend_closed closed;
    memset(&voided, 0, sizeof voided);
    memset(&closed, 0, sizeof closed);
    voided.target = stored_ref(cursor);
    voided.what = planner_fuzz_byte(cursor) % 4u;
    voided.reason = planner_fuzz_byte(cursor) % 5u;
    voided.person = fuzz_word(cursor);
    closed.month_day = fuzz_extreme_day(cursor);
    closed.person = fuzz_word(cursor);
    if (planner_fuzz_byte(cursor) % 2u == 0u) (void)planner_scene_fold(BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided);
    else (void)planner_scene_fold(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
}

static void stored_line(fuzz_cursor *cursor) {
    uint32_t line = scene_line((uint8_t)(planner_fuzz_byte(cursor) % 4u), "2026-11-02", fuzz_cents(cursor),
                               (uint8_t)(planner_fuzz_byte(cursor) % 10u));
    if (line == 0u) return;
    scene_book()->lines[line - 1u].line.booked_day = fuzz_extreme_day(cursor);
    if (planner_fuzz_byte(cursor) < 32u) scene_book()->lines[line - 1u].line.flags = planner_fuzz_byte(cursor);
}

static void stored_paper(fuzz_cursor *cursor) {
    uint8_t pick = planner_fuzz_byte(cursor);
    int32_t cents = (int32_t)fuzz_word(cursor);
    if (pick % 4u == 0u) (void)scene_invoice(cents, (uint8_t)(planner_fuzz_byte(cursor) % 4u), "Z9", NULL);
    if (pick % 4u == 1u) (void)scene_request(cents, "BG00EXMP00000000000000", "2026-11-02");
    if (pick % 4u == 2u) (void)scene_link(stored_ref(cursor), (uint8_t)(planner_fuzz_byte(cursor) % 5u), stored_ref(cursor));
    if (pick % 4u == 3u) (void)scene_request_status(stored_ref(cursor), (uint8_t)(planner_fuzz_byte(cursor) % 5u));
}

static void stored_counts(fuzz_cursor *cursor) {
    uint8_t pick = planner_fuzz_byte(cursor);
    if (pick % 5u == 0u) scene_book()->n_lines = UINT32_MAX;
    if (pick % 5u == 1u) scene_matches()->n_matches = fuzz_word(cursor);
    if (pick % 5u == 2u) scene_matches()->n_members = fuzz_word(cursor);
    if (pick % 5u == 3u) scene_invoices()->n_records = fuzz_word(cursor);
    if (pick % 5u == 4u) scene_bank()->n_requests = fuzz_word(cursor);
}

void stored_fold(fuzz_cursor *cursor) {
    uint8_t pick = planner_fuzz_byte(cursor) % STORED_KINDS;
    if (pick == 0u) stored_member(cursor);
    if (pick == 1u) stored_dissolved(cursor);
    if (pick == 2u) stored_voided(cursor);
    if (pick == 3u || pick == 4u) stored_line(cursor);
    if (pick == 5u) stored_paper(cursor);
    if (pick == 6u && planner_fuzz_byte(cursor) < 24u) stored_counts(cursor);
}

static const ev_handler *wild_row(uint16_t kind) {
    for (uint16_t row = 0; row < planner_module.handler_count; row++) {
        if (planner_module.handlers[row].kind == kind) return &planner_module.handlers[row];
    }
    return NULL;
}

static void wild_deliver(uint16_t kind, uint32_t bytes) {
    const ev_handler *row = wild_row(kind);
    call_request call;
    planner_fuzz_require(row != NULL && bytes <= sizeof wild_bytes);
    if (evcat_layout(row->entry, wild_bytes, bytes) != EVCAT_VALID) return;
    if (evcat_values(row->entry, wild_bytes, bytes) != EVCAT_VALID) return;
    memcpy(&call, wild_bytes, sizeof call);
    planner_fuzz_require(direct_handle(kind, wild_bytes, bytes) && direct_sound());
    if (direct_total() != 0u) fuzz_check_sound(kind, &call);
}

static books_match_member wild_member(fuzz_cursor *cursor) {
    books_match_member member;
    memset(&member, 0, sizeof member);
    member.kind = planner_fuzz_byte(cursor) % 6u;
    member.ref = stored_ref(cursor);
    member.amount_given = planner_fuzz_byte(cursor) < 64u ? 1u : 0u;
    member.amount_cents = member.amount_given != 0u ? fuzz_cents(cursor) : 0;
    if (member.amount_cents < 0) member.amount_cents = member.amount_cents == INT64_MIN ? 0 : -member.amount_cents;
    return member;
}

static void wild_match(fuzz_cursor *cursor) {
    books_match event;
    uint8_t count = (uint8_t)(planner_fuzz_byte(cursor) % 5u);
    memset(&event, 0, sizeof event);
    event.call = direct_call();
    event.member_count = planner_fuzz_byte(cursor) < 8u ? (uint8_t)(planner_fuzz_byte(cursor) % WILD_MEMBERS) : count;
    event.reason = planner_fuzz_byte(cursor) % 16u;
    event.each = planner_fuzz_byte(cursor) < 32u ? 1u : 0u;
    event.undocumented = planner_fuzz_byte(cursor) % 6u;
    event.night = planner_fuzz_byte(cursor) < 64u ? fuzz_extreme_day(cursor) : 0;
    event.payee = planner_fuzz_byte(cursor) < 32u ? fuzz_word(cursor) : 0u;
    event.reason_cents_given = planner_fuzz_byte(cursor) < 32u ? 1u : 0u;
    event.reason_cents = event.reason_cents_given != 0u ? fuzz_cents(cursor) : 0;
    event.note_len = (uint8_t)(planner_fuzz_byte(cursor) % 4u == 0u ? planner_fuzz_byte(cursor) % 12u : 0u);
    memset(event.note, 'n', event.note_len);
    memcpy(wild_bytes, &event, sizeof event);
    for (uint32_t member = 0; member < event.member_count; member++) {
        books_match_member held = wild_member(cursor);
        memcpy(wild_bytes + sizeof event + member * sizeof held, &held, sizeof held);
    }
    wild_deliver(BOOKS_MATCH, (uint32_t)(sizeof event + event.member_count * sizeof(books_match_member)));
}

static void wild_other(fuzz_cursor *cursor, uint8_t pick) {
    books_unmatch unmatch;
    books_void voiding;
    books_apply_suggestions apply;
    memset(&unmatch, 0, sizeof unmatch);
    memset(&voiding, 0, sizeof voiding);
    memset(&apply, 0, sizeof apply);
    unmatch.call = voiding.call = apply.call = direct_call();
    unmatch.match = stored_ref(cursor);
    unmatch.why_len = planner_fuzz_byte(cursor) % 6u;
    voiding.what = planner_fuzz_byte(cursor) % 4u;
    voiding.target = stored_ref(cursor);
    voiding.reason = planner_fuzz_byte(cursor) % 5u;
    apply.month_day = model_month_first(fuzz_extreme_day(cursor));
    apply.account = planner_fuzz_byte(cursor) % 5u;
    if (pick == 0u) memcpy(wild_bytes, &unmatch, sizeof unmatch);
    if (pick == 0u) memset(wild_bytes + sizeof unmatch, 'w', unmatch.why_len);
    if (pick == 0u) wild_deliver(BOOKS_UNMATCH, (uint32_t)sizeof unmatch + unmatch.why_len);
    if (pick == 1u) memcpy(wild_bytes, &voiding, sizeof voiding);
    if (pick == 1u) wild_deliver(BOOKS_VOID, sizeof voiding);
    if (pick == 2u) memcpy(wild_bytes, &apply, sizeof apply);
    if (pick == 2u) wild_deliver(BOOKS_APPLY_SUGGESTIONS, sizeof apply);
}

static void wild_bulk(fuzz_cursor *cursor) {
    books_apply_suggestions apply;
    uint32_t count = planner_fuzz_byte(cursor) % 48u + 24u;
    for (uint32_t line = 0; line < count; line++) {
        (void)scene_line(1, "2026-11-10", -(int64_t)(planner_fuzz_byte(cursor) % 90u) - 1, SCENE_KIND_FEE);
    }
    memset(&apply, 0, sizeof apply);
    apply.call = direct_call();
    apply.month_day = scene_day("2026-11-01");
    memcpy(wild_bytes, &apply, sizeof apply);
    wild_deliver(BOOKS_APPLY_SUGGESTIONS, sizeof apply);
}

void wild_request(fuzz_cursor *cursor) {
    uint8_t pick = planner_fuzz_byte(cursor) % 5u;
    if (pick == 4u) {
        wild_bulk(cursor);
        return;
    }
    direct_person(planner_fuzz_byte(cursor) < 8u ? 0u : SCENE_PERSON);
    if (pick == 3u) wild_match(cursor);
    else wild_other(cursor, pick);
    direct_person(SCENE_PERSON);
}
