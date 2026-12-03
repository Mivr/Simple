#include "systems/money/money/view_cash_write/tests/view_cash_write_model.h"

#include <stdio.h>
#include <string.h>

enum { LAST_NIGHT = 84005, DAY_SECONDS = 86400, HOUR_SECONDS = 3600, BASE_OFFSET = 7200, TOOL_FIRST = 7, TOOL_LIMIT = 11 };

static int64_t floor_div(int64_t value, int64_t divisor) {
    int64_t quotient = value / divisor;
    return (value % divisor != 0 && value < 0) ? quotient - 1 : quotient;
}

static int64_t days_from_civil(int64_t year, int64_t month, int64_t day) {
    int64_t shifted = month <= 2 ? year - 1 : year;
    int64_t era = floor_div(shifted, 400);
    int64_t year_of_era = shifted - era * 400;
    int64_t day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    int64_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

static void civil_from_days(int64_t days, int64_t *year, int64_t *month, int64_t *day) {
    int64_t shifted = days + 719468;
    int64_t era = floor_div(shifted, 146097);
    int64_t day_of_era = shifted - era * 146097;
    int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_index = (5 * day_of_year + 2) / 153;
    *day = day_of_year - (153 * month_index + 2) / 5 + 1;
    *month = month_index < 10 ? month_index + 3 : month_index - 9;
    *year = year_of_era + era * 400 + (*month <= 2 ? 1 : 0);
}

static int64_t last_sunday(int64_t year, int64_t month) {
    int64_t last = days_from_civil(year, month, 31);
    int64_t weekday = ((last % 7) + 7 + 4) % 7;
    return last - weekday;
}

static int64_t offset_of(int64_t utc) {
    int64_t year = 0;
    int64_t month = 0;
    int64_t day = 0;
    int64_t start = 0;
    int64_t end = 0;
    civil_from_days(floor_div(utc, DAY_SECONDS), &year, &month, &day);
    start = last_sunday(year, 3) * DAY_SECONDS + HOUR_SECONDS;
    end = last_sunday(year, 10) * DAY_SECONDS + HOUR_SECONDS;
    return utc >= start && utc < end ? BASE_OFFSET + HOUR_SECONDS : BASE_OFFSET;
}

void cwm_append_bytes(cwm_expect *expect, const unsigned char *bytes, size_t length) {
    if (expect->length + length >= sizeof expect->text) return;
    if (length > 0u) memcpy(expect->text + expect->length, bytes, length);
    expect->length += length;
}

void cwm_append(cwm_expect *expect, const char *text) {
    cwm_append_bytes(expect, (const unsigned char *)text, strlen(text));
}

void cwm_unsigned(cwm_expect *expect, uint64_t value) {
    char digits[32];
    (void)snprintf(digits, sizeof digits, "%llu", (unsigned long long)value);
    cwm_append(expect, digits);
}

void cwm_cents(cwm_expect *expect, int64_t cents) {
    char shown[48];
    uint64_t size = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    (void)snprintf(shown, sizeof shown, "%s%llu.%02llu", cents < 0 ? "-" : "", (unsigned long long)(size / 100u),
                   (unsigned long long)(size % 100u));
    cwm_append(expect, shown);
}

void cwm_date(cwm_expect *expect, int64_t night) {
    char shown[24];
    int64_t clamped = night < 0 ? 0 : (night > LAST_NIGHT ? LAST_NIGHT : night);
    int64_t year = 0;
    int64_t month = 0;
    int64_t day = 0;
    civil_from_days(clamped, &year, &month, &day);
    (void)snprintf(shown, sizeof shown, "%04lld-%02lld-%02lld", (long long)year, (long long)month, (long long)day);
    cwm_append(expect, shown);
}

void cwm_local(cwm_expect *expect, int64_t utc) {
    char shown[16];
    int64_t last = (int64_t)LAST_NIGHT * DAY_SECONDS;
    int64_t clamped = utc < 0 ? 0 : (utc > last ? last : utc);
    int64_t local = clamped + offset_of(clamped);
    int64_t day = floor_div(local, DAY_SECONDS);
    int64_t second = local - day * DAY_SECONDS;
    cwm_date(expect, day);
    (void)snprintf(shown, sizeof shown, " %02lld:%02lld", (long long)(second / HOUR_SECONDS), (long long)(second % HOUR_SECONDS / 60));
    cwm_append(expect, shown);
}

int64_t cwm_balance(const money_ledger_shared_ledger *ledger) {
    int64_t balance = 0;
    uint32_t held = ledger->n_entries < LEDGER_SHARED_ENTRIES_CAP ? ledger->n_entries : LEDGER_SHARED_ENTRIES_CAP;
    for (uint32_t index = 0; index < held; index++) {
        const money_ledger_shared_record *record = &ledger->entries[index];
        if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) continue;
        balance += record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : (int64_t)record->amount_cents;
    }
    return balance;
}

static const char *not_recorded(uint16_t tool) {
    if (tool == MONEY_TOOL_ADD_CASH_ENTRY || tool == MONEY_TOOL_BOOK_TILL_CASH) {
        return "Not added: the change could not be recorded.\n";
    }
    if (tool == MONEY_TOOL_VOID_CASH_ENTRY) return "Not voided: the change could not be recorded.\n";
    return "Not recorded: the change could not be recorded.\n";
}

static void broken(const cwm_input *input, cwm_expect *expect) {
    cwm_append(expect, not_recorded(input->answered->call.ticket.tool));
    expect->is_error = true;
    expect->whole = true;
}

static void tail_text(const cwm_input *input, cwm_expect *expect, bool is_error) {
    cwm_append_bytes(expect, input->tail, input->tail_bytes);
    cwm_append(expect, "\n");
    expect->is_error = is_error;
    expect->whole = true;
}

static bool entry_held(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    return entry >= 1u && entry <= ledger->n_entries && entry <= LEDGER_SHARED_ENTRIES_CAP;
}

static bool count_held(const money_ledger_shared_ledger *ledger, uint32_t count) {
    uint32_t used = (ledger->n_entries < LEDGER_SHARED_ENTRIES_CAP ? ledger->n_entries : LEDGER_SHARED_ENTRIES_CAP) +
                    (ledger->n_counts < LEDGER_SHARED_COUNTS_CAP ? ledger->n_counts : LEDGER_SHARED_COUNTS_CAP);
    if (count < 1u || count > ledger->n_counts || count > LEDGER_SHARED_COUNTS_CAP) return false;
    for (uint32_t slot = 0; slot < used; slot++) {
        if (ledger->order[slot] == LEDGER_SHARED_ORDER_COUNT_BASE + count - 1u) return true;
    }
    return false;
}

static const char *const weekdays[7] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

static void not_final(const cwm_input *input, cwm_expect *expect, int32_t night) {
    if (money_sales_shared_night_final(input->sales, night)) return;
    cwm_append(expect, "The night is not final yet: receipts taken in up to ");
    cwm_local(expect, money_sales_shared_taken_up_to(input->sales));
    cwm_append(expect, "; later receipts are not included.\n");
}

static void changed_heads(const cwm_input *input, cwm_expect *expect) {
    const money_answered_cash_write *answered = input->answered;
    const money_ledger_shared_record *record = &input->ledger->entries[answered->subject - 1u];
    if (answered->call.ticket.tool == MONEY_TOOL_ADD_CASH_ENTRY) {
        cwm_append(expect, "Added entry ");
        cwm_unsigned(expect, answered->subject);
        if (answered->replaces != 0u) {
            cwm_append(expect, "; it replaces voided entry ");
            cwm_unsigned(expect, answered->replaces);
        }
        cwm_append(expect, ".\n");
    } else if (answered->call.ticket.tool == MONEY_TOOL_VOID_CASH_ENTRY) {
        cwm_append(expect, "Voided entry ");
        cwm_unsigned(expect, answered->subject);
        cwm_append(expect, ".\n");
    } else {
        cwm_append(expect, "Booked entry ");
        cwm_unsigned(expect, answered->subject);
        cwm_append(expect, ": in ");
        cwm_cents(expect, record->amount_cents);
        cwm_append(expect, " from the POS cash of night ");
        cwm_date(expect, record->night);
        cwm_append(expect, " (");
        cwm_append(expect, weekdays[((record->night % 7) + 7) % 7]);
        cwm_append(expect, ").\n");
        not_final(input, expect, record->night);
    }
}

static void split_expected(cwm_expect *expect, const cwm_input *input, bool counted) {
    const money_answered_cash_write *answered = input->answered;
    static cwm_expect piece;
    size_t head_length = expect->length;
    piece.length = 0;
    memcpy(expect->head, expect->text, head_length < CWM_LINE_MAX ? head_length : CWM_LINE_MAX - 1u);
    expect->head[head_length < CWM_LINE_MAX ? head_length : CWM_LINE_MAX - 1u] = 0;
    if (counted) {
        cwm_date(&piece, input->ledger->counts[answered->subject - 1u].night);
        cwm_append(&piece, " count ");
    } else {
        cwm_date(&piece, input->ledger->entries[answered->subject - 1u].night);
        cwm_append(&piece, " entry ");
    }
    cwm_unsigned(&piece, answered->subject);
    cwm_append(&piece, ": ");
    memcpy(expect->entry_prefix, piece.text, piece.length);
    expect->entry_prefix[piece.length] = 0;
    piece.length = 0;
    cwm_append(&piece, "Book balance now: ");
    cwm_cents(&piece, cwm_balance(input->ledger));
    cwm_append(&piece, " EUR.\n");
    memcpy(expect->balance_line, piece.text, piece.length);
    expect->balance_line[piece.length] = 0;
}

static void changed(const cwm_input *input, cwm_expect *expect) {
    const money_answered_cash_write *answered = input->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool counted = tool == MONEY_TOOL_RECORD_CASH_COUNT;
    if (counted ? !count_held(input->ledger, answered->subject) : !entry_held(input->ledger, answered->subject)) {
        broken(input, expect);
        return;
    }
    if (counted) {
        cwm_append(expect, "Recorded count ");
        cwm_unsigned(expect, answered->subject);
        cwm_append(expect, ".\n");
    } else {
        changed_heads(input, expect);
    }
    split_expected(expect, input, counted);
    cwm_moved(input, expect);
    expect->is_error = false;
    expect->whole = false;
}

static void not_booked(const cwm_input *input, cwm_expect *expect) {
    const money_answered_cash_write *answered = input->answered;
    bool ours = answered->call.ticket.tool == MONEY_TOOL_BOOK_TILL_CASH && input->tail_bytes > 0u;
    if (!ours || answered->reason < 1u || answered->reason > 5u) {
        broken(input, expect);
        return;
    }
    tail_text(input, expect, answered->reason != 1u && answered->reason != 3u);
}

static void by_outcome(const cwm_input *input, cwm_expect *expect) {
    const money_answered_cash_write *answered = input->answered;
    bool texted = answered->outcome == MONEY_WRITE_BAD_ARGUMENTS || answered->outcome == MONEY_WRITE_BROKEN;
    if (answered->outcome == MONEY_WRITE_CHANGED) changed(input, expect);
    else if (answered->outcome == MONEY_WRITE_REFUSED) cwm_refusal(input, expect);
    else if (answered->outcome == MONEY_WRITE_NOT_BOOKED) not_booked(input, expect);
    else if (texted && input->tail_bytes > 0u) tail_text(input, expect, true);
    else broken(input, expect);
}

void cwm_reply(const cwm_input *input, cwm_expect *expect) {
    const money_answered_cash_write *answered = input->answered;
    uint16_t tool = answered->call.ticket.tool;
    expect->length = 0;
    if (answered->text_bytes != input->tail_bytes || tool < TOOL_FIRST || tool >= TOOL_LIMIT || !input->state_held) {
        broken(input, expect);
    } else {
        by_outcome(input, expect);
    }
    expect->text[expect->length] = 0;
}
