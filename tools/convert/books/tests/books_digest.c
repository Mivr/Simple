#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/old/old_books.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_oldlog.h"

static const uint64_t FNV_PRIME = 1099511628211u;

void digest_begin(digest_state *state) {
    state->value = 14695981039346656037u;
    memset(&state->seen, 0, sizeof state->seen);
}

void digest_sum(digest_seen *total, const digest_seen *part) {
    total->lines += part->lines;
    total->matches += part->matches;
    total->notes += part->notes;
    total->texts += part->texts;
    total->months += part->months;
    total->reports += part->reports;
}

static void byte_add(digest_state *state, uint8_t value) {
    state->value = (state->value ^ value) * FNV_PRIME;
}

void digest_number(digest_state *state, uint64_t value) {
    for (uint32_t index = 0; index < 8u; index++) byte_add(state, (uint8_t)(value >> (8u * index)));
}

void digest_text(digest_state *state, const char *bytes, size_t length) {
    digest_number(state, length);
    for (size_t index = 0; index < length; index++) byte_add(state, (uint8_t)bytes[index]);
}

void digest_line_add(digest_state *state, const digest_line *line) {
    if (line->amount != 0 || line->balance != 0) state->seen.lines++;
    if (line->name_bytes + line->reference_bytes + line->party_bytes > 0) state->seen.texts++;
    digest_number(state, (uint64_t)line->amount);
    digest_number(state, (uint64_t)line->balance);
    digest_number(state, line->name_bytes);
    digest_number(state, line->reference_bytes);
    digest_number(state, line->party_bytes);
}

void digest_match_add(digest_state *state, const digest_match *match) {
    if (match->members > 0) state->seen.matches++;
    if (match->note_bytes > 0 || match->reason_bytes > 0) state->seen.notes++;
    digest_number(state, match->members);
    digest_number(state, match->flags);
    digest_number(state, (uint64_t)match->sum);
    digest_number(state, (uint64_t)match->first_amount);
    digest_number(state, match->note_bytes);
    digest_number(state, match->reason_bytes);
}

void digest_month_add(digest_state *state, const digest_month *month) {
    if (month->closes > 0) state->seen.months++;
    for (uint32_t index = 0; index < 7u; index++) digest_number(state, (uint64_t)month->figures[index]);
    digest_number(state, month->closes);
    digest_number(state, month->state);
}

void digest_report_add(digest_state *state, const digest_report *report) {
    state->seen.reports += report->present;
    for (uint32_t index = 0; index < 5u; index++) digest_number(state, (uint64_t)report->amounts[index]);
    digest_number(state, report->present);
}

void digest_prelude(void) {
    old_fiscal_device_t device;
    memset(&device, 0, sizeof device);
    device.device = 1;
    device.register_kind = 1;
    device.pos_register = 1;
    device.from_day = 20000;
    device.vendor = 1;
    device.serial_len = 4;
    device.label_len = 3;
    memcpy(device.label, "lbl", 3);
    memcpy(device.serial, "SN01", 4);
    device.mirror = 1;
    convert_books_kit_log(OLD_FISCAL_DEVICE_SET, 1, &device, sizeof device);
}
