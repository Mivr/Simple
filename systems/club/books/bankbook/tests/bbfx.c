#include "systems/club/books/bankbook/tests/bbfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { BITS_PER_BYTE = 8, SEED_BYTES = 4, REF_MARK = 0x5A, OCTOBER_OPENING = 100000, OCTOBER_FILE = 7 };

static const char k_iban[] = "XX00TEST0000111122223333";

int32_t bbfx_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

ev_t bbfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    size_t row;
    memset(&event, 0, sizeof event);
    for (row = 0; row < bankbook_n_types; row++) {
        if (bankbook_types[row].id != type) continue;
        if (!ev_put(&event, &bankbook_types[row], payload, bytes)) memset(&event, 0xEE, sizeof event);
        return event;
    }
    memset(&event, 0xEE, sizeof event);
    return event;
}

void bbfx_reset(const bbfx_t *fixture) {
    memset(fixture->book, 0, sizeof *fixture->book);
    memset(fixture->months, 0, sizeof *fixture->months);
}

bankbook_account_t bbfx_account(const char *label, uint16_t currency, int32_t opened_day) {
    bankbook_account_t account;
    size_t length = strlen(label);
    memset(&account, 0, sizeof account);
    account.kind = BANKBOOK_ACCOUNT_BANK;
    account.currency = currency;
    account.opened_day = opened_day;
    account.iban_len = (uint8_t)strlen(k_iban);
    memcpy(account.iban, k_iban, strlen(k_iban));
    if (length > sizeof account.label) length = sizeof account.label;
    account.label_len = (uint8_t)length;
    memcpy(account.label, label, length);
    return account;
}

bankbook_statement_t bbfx_statement(uint8_t account, int32_t from_day, int32_t to_day, int64_t opening_cents,
                                    int64_t closing_cents) {
    bankbook_statement_t statement;
    memset(&statement, 0, sizeof statement);
    statement.account = account;
    statement.source = BANKBOOK_SOURCE_TYPED;
    statement.from_day = from_day;
    statement.to_day = to_day;
    statement.opening_cents = opening_cents;
    statement.closing_cents = closing_cents;
    return statement;
}

void bbfx_ref(uint32_t seed, uint8_t ref[BANKBOOK_REF_BYTES]) {
    size_t position;
    memset(ref, 0, BANKBOOK_REF_BYTES);
    for (position = 0; position < SEED_BYTES; position++) ref[position] = (uint8_t)(seed >> (BITS_PER_BYTE * position));
    ref[BANKBOOK_REF_BYTES - 1u] = REF_MARK;
}

bankbook_line_t bbfx_line(uint16_t statement, int32_t booked_day, int64_t amount_cents, uint32_t ref_seed) {
    bankbook_line_t line;
    memset(&line, 0, sizeof line);
    line.statement = statement;
    line.account = 1;
    line.kind = amount_cents > 0 ? BANKBOOK_KIND_TRANSFER_IN : BANKBOOK_KIND_TRANSFER_OUT;
    line.booked_day = booked_day;
    line.amount_cents = amount_cents;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    bbfx_ref(ref_seed, line.bank_ref);
    line.rows = 1;
    line.seq = 1;
    return line;
}

bankbook_void_t bbfx_void(uint8_t what, uint32_t id, uint8_t reason) {
    bankbook_void_t decision;
    memset(&decision, 0, sizeof decision);
    decision.id = id;
    decision.what = what;
    decision.reason = reason;
    decision.person = BBFX_PERSON;
    decision.decided_utc = eutime_local_to_utc(bbfx_day("2026-11-03"), 0, CLUB_UTC_OFFSET_S);
    return decision;
}

textparts_part_t bbfx_part(uint32_t line, uint8_t field, const char *text, size_t part) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    if (!textparts_make(core_str_from_cstr(text), part, &made)) memset(&made, 0xEE, sizeof made);
    club_id_from_u32(made.owner, line);
    made.field = field;
    return made;
}

static bool october_lines(const bbfx_t *fixture) {
    bankbook_line_t first = bbfx_line(1, bbfx_day("2026-10-03"), 25000, 1);
    bankbook_line_t second = bbfx_line(1, bbfx_day("2026-10-10"), -4000, 2);
    bankbook_line_t third = bbfx_line(1, bbfx_day("2026-10-20"), 1500, 3);
    second.seq = 2;
    third.seq = 3;
    return bbfx_put_line(fixture, &first) == BBFX_ACCEPTED && bbfx_put_line(fixture, &second) == BBFX_ACCEPTED &&
           bbfx_put_line(fixture, &third) == BBFX_ACCEPTED;
}

bool bbfx_october(const bbfx_t *fixture) {
    bankbook_account_t main_bank = bbfx_account("main-bank", BBFX_EUR, bbfx_day("2026-01-01"));
    bankbook_account_t leva_bank = bbfx_account("leva-bank", BBFX_BGN, bbfx_day("2026-01-01"));
    bankbook_statement_t statement =
        bbfx_statement(1, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), OCTOBER_OPENING, OCTOBER_OPENING + 22500);
    statement.n_lines = 3;
    statement.file = OCTOBER_FILE;
    bbfx_reset(fixture);
    if (bbfx_put_account(fixture, &main_bank) != BBFX_ACCEPTED) return false;
    if (bbfx_put_account(fixture, &leva_bank) != BBFX_ACCEPTED) return false;
    if (bbfx_put_statement(fixture, &statement) != BBFX_ACCEPTED) return false;
    return october_lines(fixture);
}
