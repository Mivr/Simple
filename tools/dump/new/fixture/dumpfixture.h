#ifndef TOOLS_DUMP_NEW_FIXTURE_DUMPFIXTURE_H
#define TOOLS_DUMP_NEW_FIXTURE_DUMPFIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FIXTURE_FIRST_TIME = 1796000000, FIXTURE_FIRST_DAY = 20787, FIXTURE_FIRST_MONTH = 20727, FIXTURE_ID_BYTES = 16 };

void dump_fixture_start(void);
const void *fixture_image(size_t *bytes);
void fixture_fact(uint16_t type, const void *payload, size_t bytes);
void fixture_calendar(void);
void fixture_people(void);
void fixture_reservations(void);
void fixture_changes(void);
void fixture_feedback(void);
void fixture_shifts(void);
void fixture_contracts(void);
void fixture_notifications(void);
void fixture_notify_states(void);
void fixture_number_id(uint8_t identifier[FIXTURE_ID_BYTES], uint32_t number);
void fixture_cut_money_texts(bool cut);
void fixture_parts(uint16_t type, uint32_t owner, uint8_t field, const char *words);
void fixture_sales(void);
void fixture_ledger(void);
void fixture_pos(void);
void fixture_bank(void);
void fixture_invoices(void);
void fixture_books(void);
void fixture_recon(void);
void fixture_month_end(void);
void fixture_money_raises(void);
void fixture_viva_raises(uint32_t nights);
size_t fixture_without_notify_head(const unsigned char *log, size_t bytes, unsigned char *out, size_t capacity);

#endif
