#include "systems/money/books/monthend/tests/monthend_model.h"

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { BAD_FIELD = 1, BAD_MONTH = 2, LOCAL_OFFSET = 7200, FIRST_DAY = 10957, LAST_DAY = 47481 };

static const unsigned eik_company[2][8] = {{1, 2, 3, 4, 5, 6, 7, 8}, {3, 4, 5, 6, 7, 8, 9, 10}};
static const unsigned eik_branch[2][4] = {{2, 7, 3, 5}, {4, 9, 5, 7}};

int64_t model_seconds(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

bool model_call_holds(const call_request *call) {
    bool ticket = call->ticket.tool <= 159u && call->ticket.reserved == 0u && call->ticket.caller >= 1u &&
                  call->ticket.caller <= 3u;
    bool address = call->address.system >= 1u && call->address.system <= 16u && call->address.slot >= 1u &&
                   call->address.slot <= 5u;
    return ticket && address && call->args_bytes <= 65472u;
}

size_t monthend_model_length(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    return length;
}

bool monthend_model_zero(const void *bytes, size_t count) {
    const unsigned char *byte = bytes;
    for (size_t index = 0; index < count; index++) {
        if (byte[index] != 0u) return false;
    }
    return true;
}

static bool model_text(const char *text, size_t capacity, size_t least, size_t most) {
    size_t length = monthend_model_length(text, capacity);
    size_t index = 0;
    if (length < least || length > most || !monthend_model_zero(text + length, capacity - length)) return false;
    while (index < length) {
        unsigned char byte = (unsigned char)text[index];
        size_t step = json_utf8_seq_len((const unsigned char *)text + index, length - index);
        if (byte < 0x20u || byte == 0x7Fu || step == 0u) return false;
        index += step;
    }
    return true;
}

static bool model_month(int32_t month_day, int64_t seconds) {
    int32_t latest = eutime_month_first(eutime_local_day(seconds, LOCAL_OFFSET));
    if (month_day < FIRST_DAY || month_day > LAST_DAY || eutime_month_first(month_day) != month_day) return false;
    return latest != 0 && month_day <= latest;
}

static bool model_item_action(uint8_t item, uint8_t action) {
    if (item < 1u || item > 9u || action < 1u || action > 3u) return false;
    if (action == 1u) return item >= 7u;
    return action == 3u || item <= 6u;
}

static bool model_subject(const books_monthend_marked *mark) {
    uint8_t most = mark->item == 1u ? 16u : (mark->item == 2u ? 8u : 0u);
    if (mark->subject == 0u) return mark->report == 0u;
    if (mark->action == 1u || mark->subject > most) return false;
    return mark->report == 0u || (mark->item == 2u && mark->report <= 2u);
}

uint8_t model_mark_rules(const books_monthend_marked *mark, int64_t seconds) {
    size_t least = mark->action == 2u ? 1u : 0u;
    size_t most = mark->action == 3u ? 0u : 48u;
    if (mark->person == 0u || seconds <= 0 || mark->reserved2 != 0u) return BAD_FIELD;
    if (!model_item_action(mark->item, mark->action) || !model_subject(mark)) return BAD_FIELD;
    if (!model_text(mark->note, sizeof mark->note, least, most)) return BAD_FIELD;
    return model_month(mark->month_day, seconds) ? MODEL_VALID : BAD_MONTH;
}

uint8_t model_close_rules(const books_monthend_closed *closing, int64_t seconds) {
    if (closing->person == 0u || seconds <= 0) return BAD_FIELD;
    return model_month(closing->month_day, seconds) ? MODEL_VALID : BAD_MONTH;
}

uint8_t model_reopen_rules(const books_monthend_reopened *reopen, int64_t seconds) {
    if (reopen->person == 0u || seconds <= 0) return BAD_FIELD;
    if (!model_text(reopen->note, sizeof reopen->note, 1u, sizeof reopen->note)) return BAD_FIELD;
    return model_month(reopen->month_day, seconds) ? MODEL_VALID : BAD_MONTH;
}

bool model_in_time(int32_t month_day, int64_t seconds) {
    return eutime_local_day(seconds, LOCAL_OFFSET) >= eutime_month_next(month_day) + 7;
}

static bool model_digit_holds(const char *digits, const unsigned *first, const unsigned *second, size_t count) {
    unsigned sum = 0, again = 0;
    for (size_t index = 0; index < count; index++) {
        sum += (unsigned)(digits[index] - '0') * first[index];
        again += (unsigned)(digits[index] - '0') * second[index];
    }
    sum %= 11u;
    if (sum == 10u) sum = (again % 11u) % 10u;
    return sum == (unsigned)(digits[count] - '0');
}

static bool model_eik(const char *eik) {
    size_t length = monthend_model_length(eik, 13u);
    if ((length != 9u && length != 13u) || !monthend_model_zero(eik + length, 13u - length)) return false;
    for (size_t index = 0; index < length; index++) {
        if (eik[index] < '0' || eik[index] > '9') return false;
    }
    if (!model_digit_holds(eik, eik_company[0], eik_company[1], 8u)) return false;
    return length == 9u || model_digit_holds(eik + 8, eik_branch[0], eik_branch[1], 4u);
}

bool model_class_rules(const books_monthend_class_set *entry) {
    if (entry->person == 0u || entry->reserved != 0u || entry->reserved2 != 0u) return false;
    return entry->supplier_class <= 9u && model_eik(entry->eik);
}
