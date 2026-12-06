#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

enum { TIME_BYTES = 8, VOID_TIME_AT = 16, CLOSED_TIME_AT = 8, MARK_TIME_AT = 16, RECON_KIND_AT = 11 };

static const char COMMAND[] = "command";

convert_rc books_convert_write_copy(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    memcpy(books->payload, old, row->old_bytes);
    return books_convert_rules(books, frame, row->new_kind, row->old_bytes);
}

static uint16_t request_of(const books_convert_row *row, uint16_t command, const unsigned char *old) {
    for (uint32_t index = 0; index < row->command_count; index++) {
        if (row->commands[index].old_command != command) continue;
        if (command == OLD_RECON_PUT_TEXT && old[RECON_KIND_AT] == OLD_RECON_TEXT_DISSOLVE) return row->commands[index].request + 1u;
        return row->commands[index].request;
    }
    return 0;
}

convert_rc books_convert_write_rejected(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    uint16_t command = 0;
    uint16_t request;
    memcpy(&command, old + row->command_at, sizeof command);
    request = request_of(row, command, old);
    if (request == 0) return books_convert_stop(frame, row->new_kind, COMMAND, command);
    memcpy(books->payload, old, row->old_bytes);
    memcpy(books->payload + row->command_at, &request, sizeof request);
    return books_convert_rules(books, frame, row->new_kind, row->old_bytes);
}

static uint32_t time_at_of(uint16_t kind) {
    if (kind == BOOKS_BANKBOOK_VOIDED) return VOID_TIME_AT;
    return kind == BOOKS_MONTHEND_MARKED ? MARK_TIME_AT : CLOSED_TIME_AT;
}

static convert_rc without_time(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    uint32_t time_at = time_at_of(row->new_kind);
    books_convert_out out = {row->new_kind, row->old_bytes - TIME_BYTES, CONVERT_TIME_WHEN, 0, 0, NULL, 0};
    memcpy(&out.when, old + time_at, sizeof out.when);
    memcpy(books->payload, old, time_at);
    memcpy(books->payload + time_at, old + time_at + TIME_BYTES, row->old_bytes - time_at - TIME_BYTES);
    return books_convert_emit(books, frame, &out);
}

convert_rc books_convert_write_voided(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    return without_time(books, row, old, frame);
}

convert_rc books_convert_write_month_mark(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                          convert *frame) {
    return without_time(books, row, old, frame);
}

convert_rc books_convert_write_closed(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    return without_time(books, row, old, frame);
}

convert_rc books_convert_write_reopened(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                        convert *frame) {
    return without_time(books, row, old, frame);
}
