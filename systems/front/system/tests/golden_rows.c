#include "systems/front/system/tests/golden_rows.h"

#include <stdlib.h>
#include <string.h>

static bool line_has_key(const unsigned char *line, size_t room, const char *key) {
    size_t key_length = strlen(key);
    return room > key_length && memcmp(line, key, key_length) == 0 && line[key_length] == ' ';
}

static const unsigned char *next_line(const unsigned char *line, size_t *room) {
    const unsigned char *end = memchr(line, '\n', *room);
    size_t used = end == NULL ? *room : (size_t)(end - line) + 1;
    *room -= used;
    return line + used;
}

static const unsigned char *find_line(golden_file file, const char *key, size_t nth, size_t *line_length) {
    const unsigned char *line = file.bytes;
    size_t room = file.length;
    while (room > 0) {
        const unsigned char *end = memchr(line, '\n', room);
        size_t length = end == NULL ? room : (size_t)(end - line);
        if (line_has_key(line, length, key) && nth-- == 0) {
            *line_length = length;
            return line;
        }
        line = next_line(line, &room);
    }
    return NULL;
}

size_t golden_count(golden_file file, const char *key) {
    size_t count = 0;
    size_t length = 0;
    while (find_line(file, key, count, &length) != NULL) count++;
    return count;
}

bool golden_value(golden_file file, golden_key key, char *out, size_t capacity) {
    size_t length = 0;
    const unsigned char *line = find_line(file, key.name, key.nth, &length);
    size_t skip = strlen(key.name) + 1;
    if (line == NULL || length - skip >= capacity) return false;
    memcpy(out, line + skip, length - skip);
    out[length - skip] = '\0';
    return true;
}

bool golden_equals(golden_file file, const char *key, size_t nth, const char *expected) {
    size_t length = 0;
    const unsigned char *line = find_line(file, key, nth, &length);
    size_t skip = strlen(key) + 1;
    return line != NULL && length - skip == strlen(expected) && memcmp(line + skip, expected, length - skip) == 0;
}

bool golden_number(golden_file file, const char *key, size_t nth, uint32_t *number) {
    char value[GOLDEN_VALUE_BYTES];
    char *end = NULL;
    unsigned long parsed;
    if (!golden_value(file, (golden_key){key, nth}, value, sizeof value) || value[0] == '\0') return false;
    parsed = strtoul(value, &end, 10);
    *number = (uint32_t)parsed;
    return *end == '\0' && parsed <= UINT32_MAX;
}

golden_file golden_people(void) { return (golden_file){golden_rows_people, golden_rows_people_len}; }

golden_file golden_reservations(void) { return (golden_file){golden_rows_reservations, golden_rows_reservations_len}; }

golden_file golden_server(void) { return (golden_file){golden_rows_server, golden_rows_server_len}; }

golden_file golden_calendar(void) { return (golden_file){golden_rows_calendar, golden_rows_calendar_len}; }

golden_file golden_feedback(void) { return (golden_file){golden_rows_feedback, golden_rows_feedback_len}; }

golden_file golden_labour(void) { return (golden_file){golden_rows_labour, golden_rows_labour_len}; }

golden_file golden_shifts(void) { return (golden_file){golden_rows_shifts, golden_rows_shifts_len}; }

golden_file golden_notifications(void) { return (golden_file){golden_rows_notifications, golden_rows_notifications_len}; }

golden_file golden_bank(void) { return (golden_file){golden_rows_bank, golden_rows_bank_len}; }

golden_file golden_books(void) { return (golden_file){golden_rows_books, golden_rows_books_len}; }

golden_file golden_cash(void) { return (golden_file){golden_rows_cash, golden_rows_cash_len}; }

golden_file golden_invoices(void) { return (golden_file){golden_rows_invoices, golden_rows_invoices_len}; }

golden_file golden_money(void) { return (golden_file){golden_rows_money, golden_rows_money_len}; }

golden_file golden_monthend(void) { return (golden_file){golden_rows_monthend, golden_rows_monthend_len}; }

golden_file golden_pos(void) { return (golden_file){golden_rows_pos, golden_rows_pos_len}; }

golden_file golden_sync(void) { return (golden_file){golden_rows_sync, golden_rows_sync_len}; }
