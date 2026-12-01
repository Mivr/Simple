#ifndef BANKBOOK_TESTS_BBFX_H
#define BANKBOOK_TESTS_BBFX_H

#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/monthend/monthend.h"

enum { BBFX_PERSON = 51, BBFX_FACTS_CAP = 1, BBFX_EUR = 978, BBFX_BGN = 975, BBFX_USD = 840 };

enum { BBFX_NOTHING = 100, BBFX_ACCEPTED = 101, BBFX_ODD = 102 };

typedef struct {
    bankbook_slice_t *book;
    monthend_slice_t *months;
} bbfx_t;

int32_t bbfx_day(const char *text);
ev_t bbfx_ev(uint16_t type, const void *payload, size_t bytes);
void bbfx_reset(const bbfx_t *fixture);

bankbook_account_t bbfx_account(const char *label, uint16_t currency, int32_t opened_day);
bankbook_statement_t bbfx_statement(uint8_t account, int32_t from_day, int32_t to_day, int64_t opening_cents,
                                    int64_t closing_cents);
bankbook_line_t bbfx_line(uint16_t statement, int32_t booked_day, int64_t amount_cents, uint32_t ref_seed);
bankbook_void_t bbfx_void(uint8_t what, uint32_t id, uint8_t reason);
textparts_part_t bbfx_part(uint32_t line, uint8_t field, const char *text, size_t part);
void bbfx_ref(uint32_t seed, uint8_t ref[BANKBOOK_REF_BYTES]);

unsigned bbfx_react(const bbfx_t *fixture, const ev_t *command, ev_t *out);
unsigned bbfx_run(const bbfx_t *fixture, uint16_t type, const void *payload, size_t bytes, ev_t *out);
bankbook_rejected_t bbfx_rejected(const ev_t *event);

uint8_t bbfx_put_account(const bbfx_t *fixture, const bankbook_account_t *account);
uint8_t bbfx_put_statement(const bbfx_t *fixture, const bankbook_statement_t *statement);
uint8_t bbfx_put_line(const bbfx_t *fixture, const bankbook_line_t *line);
uint8_t bbfx_put_part(const bbfx_t *fixture, const textparts_part_t *part);
uint8_t bbfx_put_text(const bbfx_t *fixture, uint32_t line, uint8_t field, const char *text);
uint8_t bbfx_put_void(const bbfx_t *fixture, const bankbook_void_t *decision);

bool bbfx_close_month(const bbfx_t *fixture, int32_t month_first);
bool bbfx_reopen_month(const bbfx_t *fixture, int32_t month_first);

bool bbfx_october(const bbfx_t *fixture);
#endif
