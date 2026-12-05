#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { INVOICES_ASK_HEX_PER_BYTE = 2, INVOICES_ASK_NIBBLE_BITS = 4, INVOICES_ASK_LETTER_VALUE = 10 };

static const args_field invoices_ask_offset_field = {.name = "offset",
                                                     .wrong = "offset: give a whole number from 0 to 8192.",
                                                     .low = 0,
                                                     .high = INVOICES_OFFSET_MAX};

bool invoices_ask_keys(const invoices_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    return args_known(run->reader, &keys);
}

void invoices_ask_fail_number(const invoices_ask_run *run, const char *before, uint64_t number, const char *after) {
    if (args_failing(run->reader)) return;
    args_fail(run->reader, before);
    core_buf_put_u64(run->reader->text, number);
    core_buf_put_str(run->reader->text, core_str_from_cstr(after));
}

args_rc invoices_ask_invoice(const invoices_ask_run *run, const char *missing, uint32_t *invoice) {
    args_field field = {.name = "invoice_id", .missing = missing,
                        .wrong = "invoice_id: give a whole number from 1 to 8192.", .low = 1, .high = INVOICES_ID_MAX};
    uint64_t number = 0;
    args_rc given = args_u64(run->reader, &field, &number);
    if (given != ARGS_GIVEN) return given;
    *invoice = (uint32_t)number;
    if (!invoices_ask_bound(run) || money_invoices_exists(run->invoices, *invoice)) return ARGS_GIVEN;
    invoices_ask_fail_number(run, "invoice_id: no invoice ", number, ".");
    return ARGS_FAILED;
}

void invoices_ask_offset(const invoices_ask_run *run, uint32_t *offset) {
    uint64_t number = 0;
    if (args_u64(run->reader, &invoices_ask_offset_field, &number) == ARGS_GIVEN) *offset = (uint32_t)number;
}

static bool invoices_ask_hex(char digit, uint8_t *value) {
    if (digit >= '0' && digit <= '9') {
        *value = (uint8_t)(digit - '0');
    } else if (digit >= 'a' && digit <= 'f') {
        *value = (uint8_t)(digit - 'a' + INVOICES_ASK_LETTER_VALUE);
    } else if (digit >= 'A' && digit <= 'F') {
        *value = (uint8_t)(digit - 'A' + INVOICES_ASK_LETTER_VALUE);
    } else {
        return false;
    }
    return true;
}

bool invoices_ask_checksum(core_str_t digits, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    if (digits.ptr == NULL || digits.len != INVOICES_CHECKSUM_BYTES * INVOICES_ASK_HEX_PER_BYTE) return false;
    for (size_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) {
        uint8_t high = 0;
        uint8_t low = 0;
        const char *pair = digits.ptr + index * INVOICES_ASK_HEX_PER_BYTE;
        if (!invoices_ask_hex(pair[0], &high) || !invoices_ask_hex(pair[1], &low)) return false;
        checksum[index] = (uint8_t)(high << INVOICES_ASK_NIBBLE_BITS | low);
    }
    return true;
}

void invoices_ask_copy_code(char *target, uint8_t *length, core_str_t code, size_t capacity) {
    size_t bytes = code.len < capacity ? code.len : capacity;
    if (bytes > 0u) memcpy(target, code.ptr, bytes);
    *length = (uint8_t)bytes;
}
