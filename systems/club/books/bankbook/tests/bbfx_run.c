#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

enum { CLOSE_ON_DAY = 10, REOPEN_ON_DAY = 11, NOON_S = 43200 };

unsigned bbfx_react(const bbfx_t *fixture, const ev_t *command, ev_t *out) {
    const void *slices[2];
    rx_emit_t emit;
    slices[0] = fixture->book;
    slices[1] = fixture->months;
    emit.ev = out;
    emit.n = 0;
    emit.cap = BBFX_FACTS_CAP;
    bankbook_react(slices, command, &emit);
    return emit.n;
}

unsigned bbfx_run(const bbfx_t *fixture, uint16_t type, const void *payload, size_t bytes, ev_t *out) {
    ev_t command = bbfx_ev(type, payload, bytes);
    unsigned emitted = bbfx_react(fixture, &command, out);
    if (emitted == 1) bankbook_fold(fixture->book, &out[0]);
    return emitted;
}

bankbook_rejected_t bbfx_rejected(const ev_t *event) {
    bankbook_rejected_t rejected;
    size_t row;
    memset(&rejected, 0xFF, sizeof rejected);
    for (row = 0; row < bankbook_n_types; row++) {
        if (bankbook_types[row].id != BANKBOOK_REJECTED) continue;
        if (!ev_get(event, &bankbook_types[row], &rejected, sizeof rejected)) rejected.reason = 0xFF;
    }
    return rejected;
}

static uint8_t outcome(const bbfx_t *fixture, uint16_t type, const void *payload, size_t bytes, uint16_t fact) {
    ev_t out[BBFX_FACTS_CAP];
    unsigned emitted = bbfx_run(fixture, type, payload, bytes, out);
    if (emitted == 0) return BBFX_NOTHING;
    if (emitted != 1) return BBFX_ODD;
    if (out[0].h.type == fact) return BBFX_ACCEPTED;
    if (out[0].h.type == BANKBOOK_REJECTED) return bbfx_rejected(&out[0]).reason;
    return BBFX_ODD;
}

uint8_t bbfx_put_account(const bbfx_t *fixture, const bankbook_account_t *account) {
    return outcome(fixture, BANKBOOK_PUT_ACCOUNT, account, sizeof *account, BANKBOOK_ACCOUNT_SET);
}

uint8_t bbfx_put_statement(const bbfx_t *fixture, const bankbook_statement_t *statement) {
    return outcome(fixture, BANKBOOK_PUT_STATEMENT, statement, sizeof *statement, BANKBOOK_STATEMENT_SET);
}

uint8_t bbfx_put_line(const bbfx_t *fixture, const bankbook_line_t *line) {
    return outcome(fixture, BANKBOOK_PUT_LINE, line, sizeof *line, BANKBOOK_LINE_SET);
}

uint8_t bbfx_put_part(const bbfx_t *fixture, const textparts_part_t *part) {
    return outcome(fixture, BANKBOOK_PUT_TEXT, part, sizeof *part, BANKBOOK_TEXT_SET);
}

uint8_t bbfx_put_text(const bbfx_t *fixture, uint32_t line, uint8_t field, const char *text) {
    size_t parts = textparts_count(core_str_from_cstr(text)), part;
    uint8_t result = BBFX_ODD;
    for (part = 0; part < parts; part++) {
        textparts_part_t made = bbfx_part(line, field, text, part);
        result = bbfx_put_part(fixture, &made);
        if (result != BBFX_ACCEPTED) return result;
    }
    return result;
}

uint8_t bbfx_put_void(const bbfx_t *fixture, const bankbook_void_t *decision) {
    return outcome(fixture, BANKBOOK_VOID, decision, sizeof *decision, BANKBOOK_VOIDED);
}

static unsigned month_command(const bbfx_t *fixture, uint16_t type, const void *payload, size_t bytes) {
    const void *slices[1];
    ev_t command, out[1];
    rx_emit_t emit;
    size_t row;
    memset(&command, 0, sizeof command);
    for (row = 0; row < monthend_n_types; row++) {
        if (monthend_types[row].id == type && !ev_put(&command, &monthend_types[row], payload, bytes)) return 0;
    }
    slices[0] = fixture->months;
    emit.ev = out;
    emit.n = 0;
    emit.cap = 1;
    monthend_react(slices, &command, &emit);
    if (emit.n != 1) return emit.n;
    monthend_fold(fixture->months, &out[0]);
    return out[0].h.type;
}

static int64_t decided_after(int32_t month_first, int32_t day_of_next) {
    return eutime_local_to_utc(eutime_month_next(month_first) + day_of_next - 1, NOON_S, CLUB_UTC_OFFSET_S);
}

bool bbfx_close_month(const bbfx_t *fixture, int32_t month_first) {
    monthend_close_t closing;
    memset(&closing, 0, sizeof closing);
    closing.month_day = month_first;
    closing.person = BBFX_PERSON;
    closing.decided_utc = decided_after(month_first, CLOSE_ON_DAY);
    return month_command(fixture, MONTHEND_CLOSE, &closing, sizeof closing) == MONTHEND_CLOSED;
}

bool bbfx_reopen_month(const bbfx_t *fixture, int32_t month_first) {
    monthend_reopen_t reopen;
    memset(&reopen, 0, sizeof reopen);
    reopen.month_day = month_first;
    reopen.person = BBFX_PERSON;
    reopen.decided_utc = decided_after(month_first, REOPEN_ON_DAY);
    memcpy(reopen.note, "Late fee", strlen("Late fee"));
    return month_command(fixture, MONTHEND_REOPEN, &reopen, sizeof reopen) == MONTHEND_REOPENED;
}
