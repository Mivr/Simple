#ifndef SYSTEMS_FRONT_SYSTEM_TESTS_GOLDEN_ROWS_H
#define SYSTEMS_FRONT_SYSTEM_TESTS_GOLDEN_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/parity/golden/rows_bank.h"
#include "tools/parity/golden/rows_books.h"
#include "tools/parity/golden/rows_calendar.h"
#include "tools/parity/golden/rows_cash.h"
#include "tools/parity/golden/rows_feedback.h"
#include "tools/parity/golden/rows_invoices.h"
#include "tools/parity/golden/rows_labour.h"
#include "tools/parity/golden/rows_money.h"
#include "tools/parity/golden/rows_monthend.h"
#include "tools/parity/golden/rows_notifications.h"
#include "tools/parity/golden/rows_people.h"
#include "tools/parity/golden/rows_pos.h"
#include "tools/parity/golden/rows_reservations.h"
#include "tools/parity/golden/rows_server.h"
#include "tools/parity/golden/rows_shifts.h"
#include "tools/parity/golden/rows_sync.h"

enum { GOLDEN_VALUE_BYTES = 64 };

typedef struct golden_file {
    const unsigned char *bytes;
    size_t length;
} golden_file;

typedef struct golden_key {
    const char *name;
    size_t nth;
} golden_key;

golden_file golden_bank(void);
golden_file golden_books(void);
golden_file golden_calendar(void);
golden_file golden_cash(void);
golden_file golden_feedback(void);
golden_file golden_invoices(void);
golden_file golden_labour(void);
golden_file golden_money(void);
golden_file golden_monthend(void);
golden_file golden_notifications(void);
golden_file golden_people(void);
golden_file golden_pos(void);
golden_file golden_reservations(void);
golden_file golden_server(void);
golden_file golden_shifts(void);
golden_file golden_sync(void);
size_t golden_count(golden_file file, const char *key);
bool golden_value(golden_file file, golden_key key, char *out, size_t capacity);
bool golden_equals(golden_file file, const char *key, size_t nth, const char *expected);
bool golden_number(golden_file file, const char *key, size_t nth, uint32_t *number);

#endif
