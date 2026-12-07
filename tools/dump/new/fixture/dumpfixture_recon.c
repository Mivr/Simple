#include <string.h>

#include "tools/convert/books/old/old_books.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum { RECON_LINE = 1, RECON_REASON = 5, RECON_UNKNOWN = 2, REASON_FEE = 1, RECORDER = 3, DECIDER = 4 };

static void member_payload(old_recon_member_t *payload, uint32_t match, uint8_t kind, int64_t amount) {
    memset(payload, 0, sizeof *payload);
    payload->match = match;
    payload->kind = kind;
    payload->person = RECORDER;
    payload->night = FIXTURE_FIRST_DAY - 10;
    payload->amount_cents = amount;
    payload->decided_utc = FIXTURE_FIRST_TIME;
}

static void member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    old_recon_member_t payload;
    member_payload(&payload, match, kind, amount);
    payload.ref = ref;
    fixture_fact(OLD_RECON_MEMBER_ADDED, &payload, sizeof payload);
}

static void member_with_note(uint32_t match, uint32_t ref, int64_t amount, const char *note) {
    old_recon_member_t payload;
    member_payload(&payload, match, RECON_LINE, amount);
    payload.ref = ref;
    payload.note_len = (uint8_t)strlen(note);
    fixture_fact(OLD_RECON_MEMBER_ADDED, &payload, sizeof payload);
    fixture_parts(OLD_RECON_TEXT_SET, match, OLD_RECON_TEXT_NOTE, note);
}

static void reason(uint32_t match, uint8_t why, int64_t amount) {
    old_recon_member_t payload;
    member_payload(&payload, match, RECON_REASON, amount);
    payload.reason = why;
    fixture_fact(OLD_RECON_MEMBER_ADDED, &payload, sizeof payload);
}

static void dissolve(uint32_t match, const char *why) {
    old_recon_dissolve_t payload;
    memset(&payload, 0, sizeof payload);
    payload.match = match;
    payload.person = DECIDER;
    payload.decided_utc = FIXTURE_FIRST_TIME + 50;
    payload.reason_len = (uint8_t)strlen(why);
    fixture_fact(OLD_RECON_DISSOLVED, &payload, sizeof payload);
    fixture_parts(OLD_RECON_TEXT_SET, match, OLD_RECON_TEXT_DISSOLVE, why);
}

void fixture_recon(void) {
    old_recon_rejected_t rejected;
    member_with_note(1, 1, 20000, "match note");
    member(1, RECON_REASON, 1, -20000);
    reason(1, REASON_FEE, 0);
    member(2, RECON_LINE, 2, 10000);
    dissolve(2, "wrong");
    fixture_cut_money_texts(true);
    member_with_note(3, 3, 500, "A note on this match that is long enough to take two parts and loses its last");
    fixture_cut_money_texts(false);
    memset(&rejected, 0, sizeof rejected);
    rejected.match = 9;
    rejected.command = OLD_RECON_ADD_MEMBER;
    rejected.reason = RECON_UNKNOWN;
    fixture_fact(OLD_RECON_REJECTED, &rejected, sizeof rejected);
}
