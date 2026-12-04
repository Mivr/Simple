#include "systems/venue/staff/view_records/tests/view_records_model.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

static const rm_input *current;


const rm_input *rm_in(void) {
    return current;
}

void rm_put(rm_buf *buf, const char *bytes, size_t length) {
    if (buf->used + length >= buf->cap) abort();
    if (length > 0) memcpy(buf->text + buf->used, bytes, length);
    buf->used += length;
}

void rm_text(rm_buf *buf, const char *text) {
    rm_put(buf, text, strlen(text));
}

void rm_number(rm_buf *buf, uint64_t value) {
    char digits[24];
    int length = snprintf(digits, sizeof digits, "%llu", (unsigned long long)value);
    rm_put(buf, digits, (size_t)length);
}

static int32_t clamped(int32_t day) {
    return day < 0 ? 0 : (day > VIEW_RECORDS_NIGHT_MAX ? VIEW_RECORDS_NIGHT_MAX : day);
}

void rm_day(rm_buf *buf, int32_t day) {
    char shown[16];
    rm_put(buf, shown, eutime_day_to_text(clamped(day), shown, sizeof shown));
}

void rm_month(rm_buf *buf, int32_t day) {
    char shown[16];
    rm_put(buf, shown, eutime_month_to_text(eutime_month_first(clamped(day)), shown, sizeof shown));
}

void rm_hm(rm_buf *buf, int64_t minutes) {
    char shown[40];
    unsigned long long size = minutes < 0 ? 0ull - (unsigned long long)minutes : (unsigned long long)minutes;
    int length = snprintf(shown, sizeof shown, "%s%llu:%02llu", minutes < 0 ? "-" : "", size / 60ull, size % 60ull);
    rm_put(buf, shown, (size_t)length);
}

void rm_clock(rm_buf *buf, int64_t utc) {
    int64_t last = (int64_t)(VIEW_RECORDS_NIGHT_MAX + 1) * 86400 - 1;
    int64_t inside = utc < 0 ? 0 : (utc > last ? last : utc);
    int64_t local = inside + eutime_offset_s(inside, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = local % 86400;
    char shown[16];
    int length = snprintf(shown, sizeof shown, "%02d:%02d", (int)(second / 3600), (int)(second % 3600 / 60));
    rm_put(buf, shown, (size_t)length);
}

void rm_count(rm_buf *buf, uint64_t count, const char *one, const char *many) {
    rm_number(buf, count);
    rm_text(buf, " ");
    rm_text(buf, count == 1u ? one : many);
}

size_t rm_field(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return end == NULL ? capacity : (size_t)(end - field);
}

void rm_name(rm_buf *buf, uint32_t person) {
    const venue_people_people *people = current->people;
    bool known = person >= 1u && person <= PEOPLE_CAP && person <= people->n_people;
    size_t length = known ? rm_field(people->person[person - 1u].name, PEOPLE_NAME_MAX) : 0u;
    if (length == 0u) {
        rm_text(buf, "person ");
        rm_number(buf, person);
        return;
    }
    rm_put(buf, people->person[person - 1u].name, length);
}

void rm_person(rm_buf *buf, uint32_t person) {
    rm_name(buf, person);
    rm_text(buf, " (");
    rm_number(buf, person);
    rm_text(buf, ")");
}

void rm_position(rm_buf *buf, uint8_t position) {
    const shifts_roster *roster = current->roster;
    if (position == 0u || position > 32u || roster->position[position - 1u].number != position) {
        rm_text(buf, "position ");
        rm_number(buf, position);
        return;
    }
    rm_put(buf, roster->position[position - 1u].name, rm_field(roster->position[position - 1u].name, 24));
}

const char *rm_rule_word(uint8_t rule) {
    static const char *const words[16] = {"UNKNOWN_RULE", "SHIFT_TOO_LONG", "REST_SHORT", "WEEKLY_REST_SHORT", "WEEK_TOO_LONG",
                                          "ABOVE_NORM", "BELOW_NORM", "OUTSIDE_CONTRACT", "NO_MEDICAL", "NOT_REGISTERED",
                                          "NOT_DECLARED", "CIVIL_ON_SHIFT", "NOT_APPROVED", "TIMES_NOT_CONFIRMED",
                                          "APPROVED_LATE", "CHANGED_SINCE_APPROVAL"};
    return rule >= 16 ? words[0] : words[rule];
}

static void put_day_or(rm_buf *buf, int32_t day, const char *none) {
    if (day == 0) {
        rm_text(buf, none);
        return;
    }
    rm_day(buf, day);
}

static void terms(rm_buf *buf, const staff_contract *contract) {
    static const char *const kinds[5] = {"none", "part_time", "full_time", "owner", "civil"};
    rm_text(buf, kinds[contract->kind > 4 ? 0 : contract->kind]);
    rm_text(buf, " | ");
    if (contract->daily_minutes == 0) {
        rm_text(buf, "no daily hours");
    } else {
        rm_hm(buf, contract->daily_minutes);
        rm_text(buf, " a day");
    }
    rm_text(buf, " | ");
    if (contract->reference_months == 0) {
        rm_text(buf, "no summarised time");
        return;
    }
    rm_text(buf, "summarised ");
    rm_count(buf, contract->reference_months, "month", "months");
    rm_text(buf, " from ");
    rm_month(buf, contract->period_start_day);
}

void rm_contract_line(rm_buf *buf, const staff_contract *contract) {
    rm_text(buf, "Contract ");
    rm_number(buf, contract->contract);
    rm_text(buf, " | ");
    rm_person(buf, contract->person);
    rm_text(buf, " | ");
    terms(buf, contract);
    rm_text(buf, " | ");
    rm_day(buf, contract->start_day);
    rm_text(buf, " to ");
    put_day_or(buf, contract->end_day, "open");
    rm_text(buf, " | register ");
    put_day_or(buf, contract->register_day, "not yet");
    rm_text(buf, " | medical ");
    put_day_or(buf, contract->medical_day, "none");
    if ((contract->flags & 1u) != 0u) rm_text(buf, " | night worker");
    if (contract->position != 0) {
        rm_text(buf, " | position ");
        rm_position(buf, contract->position);
    }
    if (contract->break_minutes != 0) {
        rm_text(buf, " | break ");
        rm_number(buf, contract->break_minutes);
        rm_text(buf, " min");
    }
    rm_text(buf, "\n");
}

static void role_names(rm_buf *buf, uint8_t role) {
    bool any = false;
    for (unsigned position = 1; position <= 32u; position++) {
        const shifts_position *held = &current->roster->position[position - 1u];
        if (held->number != position || current->book->role[position - 1u].role != role) continue;
        if (any) rm_text(buf, ", ");
        rm_position(buf, (uint8_t)position);
        any = true;
    }
    if (!any) rm_text(buf, "none");
}

void rm_positions_line(rm_buf *buf) {
    rm_text(buf, "Positions: bar ");
    role_names(buf, 1);
    rm_text(buf, "; door ");
    role_names(buf, 2);
    rm_text(buf, "; others not counted.\n");
}

static void list_contracts(rm_buf *buf) {
    uint32_t held = current->book->n_contracts < 64u ? current->book->n_contracts : 64u;
    rm_text(buf, "Contracts: ");
    rm_number(buf, held);
    rm_text(buf, ".\n");
    for (uint32_t index = 0; index < held; index++) rm_contract_line(buf, &current->book->contract[index]);
    rm_positions_line(buf);
}

static void set_contract(rm_buf *buf) {
    const staff_answered_records *answered = current->answered;
    const staff_contract *held = &current->book->contract[answered->contract - 1u];
    if (answered->outcome == STAFF_OUTCOME_UNCHANGED) {
        rm_text(buf, "Unchanged.\n");
    } else {
        rm_text(buf, answered->shifts != 0u ? "Added contract " : "Changed contract ");
        rm_number(buf, answered->contract);
        if (answered->shifts != 0u) {
            rm_text(buf, " for ");
            rm_person(buf, held->person);
        }
        rm_text(buf, ".\n");
    }
    rm_contract_line(buf, held);
}

static void set_role(rm_buf *buf) {
    static const char *const words[3] = {"none", "bar", "door"};
    static const char *const counted[3] = {"neither", "bar staff", "door staff"};
    const staff_answered_records *answered = current->answered;
    uint8_t held = current->book->role[answered->position - 1u].role;
    if (answered->outcome == STAFF_OUTCOME_UNCHANGED) {
        rm_text(buf, "Unchanged: ");
        rm_position(buf, answered->position);
        rm_text(buf, " already counts as ");
        rm_text(buf, counted[held <= 2u ? held : 0u]);
        rm_text(buf, ".\n");
    } else {
        rm_text(buf, "Shifts of ");
        rm_position(buf, answered->position);
        rm_text(buf, answered->role == 0 ? " no longer count as staff.\n" : " now count as ");
        if (answered->role != 0) {
            rm_text(buf, words[answered->role]);
            rm_text(buf, " staff.\n");
        }
    }
    rm_positions_line(buf);
}

static void approved(rm_buf *buf) {
    const staff_answered_records *answered = current->answered;
    rm_text(buf, "Approved the schedule of ");
    rm_month(buf, answered->month_day);
    rm_text(buf, ": ");
    rm_count(buf, answered->shifts, "shift, ", "shifts, ");
    rm_hm(buf, answered->minutes);
    rm_text(buf, " planned.\n");
    if (answered->late != 0) rm_text(buf, "Approved after the month started.\n");
}

static const char *object_of(uint16_t tool) {
    return tool == STAFF_TOOL_SET_ROLE ? "role" : (tool == STAFF_TOOL_APPROVE_SCHEDULE ? "schedule" : "contract");
}

static void refusal_words(rm_buf *buf, const char *object, uint8_t reason, bool schedule) {
    char other[64];
    switch (reason) {
        case 1: snprintf(other, sizeof other, "the %s is not valid (a field outside its limits)", object); rm_text(buf, other); break;
        case 2: rm_text(buf, "the dates are not valid (end_date before start_date, or a day outside its range)"); break;
        case 3: rm_text(buf, "the person, contract or position is not known"); break;
        case 5: rm_text(buf, "the person of a contract cannot change; add a new contract"); break;
        case 6: rm_text(buf, schedule ? "the schedule store is full (240 approvals, 8192 rows)" : "the list of contracts is full (64)"); break;
        case 7: rm_text(buf, "the shifts changed while approving"); break;
        default: snprintf(other, sizeof other, "the change is not valid (reason %u)", (unsigned)reason); rm_text(buf, other); break;
    }
}

static void refusal(rm_buf *buf, const char *done) {
    const staff_answered_records *answered = current->answered;
    rm_text(buf, "Refused: ");
    refusal_words(buf, object_of(answered->call.ticket.tool), answered->reason, answered->call.ticket.tool == STAFF_TOOL_APPROVE_SCHEDULE);
    rm_text(buf, answered->reason == 5 ? ". Nothing " : "; nothing ");
    rm_text(buf, done);
    rm_text(buf, ".\n");
}

static void approval_refused(rm_buf *buf) {
    const staff_answered_records *answered = current->answered;
    if (answered->reason == 7) {
        rm_text(buf, "Not approved: the shifts changed while approving; call again.\n");
    } else if (answered->reason != 0) {
        refusal(buf, "approved");
    } else {
        rm_blocking(buf, answered->month_day);
    }
}

static void refused(rm_buf *buf) {
    const staff_answered_records *answered = current->answered;
    if (answered->call.ticket.tool == STAFF_TOOL_APPROVE_SCHEDULE) {
        approval_refused(buf);
    } else if (answered->reason == 4 && answered->shifts != 0u) {
        rm_text(buf, "Refused: ");
        rm_person(buf, answered->person);
        rm_text(buf, " already has contract ");
        rm_number(buf, answered->shifts);
        rm_text(buf, " on ");
        rm_day(buf, answered->month_day);
        rm_text(buf, "; end it first. Nothing changed.\n");
    } else {
        refusal(buf, "changed");
    }
}

static void broken(rm_buf *buf) {
    uint16_t tool = current->answered->call.ticket.tool;
    if (tool == STAFF_TOOL_SET_CONTRACT || tool == STAFF_TOOL_SET_ROLE) {
        rm_text(buf, "Not changed: the change could not be recorded.\n");
    } else if (tool == STAFF_TOOL_APPROVE_SCHEDULE) {
        rm_text(buf, "Not approved: the change could not be recorded.\n");
    } else {
        rm_text(buf, "the labour tools are not available.\n");
    }
}

static bool outcome_fits(uint16_t tool, uint8_t outcome) {
    bool reads = tool == STAFF_TOOL_LIST_CONTRACTS || tool == STAFF_TOOL_EXPORT_SCHEDULE;
    if (reads) return outcome == STAFF_OUTCOME_READ;
    if (tool == STAFF_TOOL_APPROVE_SCHEDULE) return outcome == STAFF_OUTCOME_CHANGED || outcome == STAFF_OUTCOME_REFUSED;
    return outcome == STAFF_OUTCOME_CHANGED || outcome == STAFF_OUTCOME_UNCHANGED || outcome == STAFF_OUTCOME_REFUSED;
}

static bool month_first(int32_t month_day) {
    return month_day >= 10957 && month_day <= 47481 && eutime_month_first(month_day) == month_day;
}

static bool contract_holds(const staff_answered_records *answered) {
    if (answered->outcome == STAFF_OUTCOME_REFUSED) return true;
    return answered->contract >= 1u && answered->contract <= current->book->n_contracts && answered->contract <= 64u;
}

static bool role_holds(const staff_answered_records *answered) {
    if (answered->outcome == STAFF_OUTCOME_REFUSED) return true;
    return answered->role <= 2 && answered->position >= 1 && answered->position <= 32;
}

static bool fields_hold(void) {
    const staff_answered_records *answered = current->answered;
    switch (answered->call.ticket.tool) {
        case STAFF_TOOL_SET_CONTRACT: return contract_holds(answered);
        case STAFF_TOOL_SET_ROLE: return role_holds(answered);
        case STAFF_TOOL_APPROVE_SCHEDULE: return month_first(answered->month_day);
        case STAFF_TOOL_EXPORT_SCHEDULE: return month_first(answered->month_day) && answered->part >= 1 && answered->part <= 2;
        default: return true;
    }
}

static void body(rm_buf *buf) {
    const staff_answered_records *answered = current->answered;
    switch (answered->call.ticket.tool) {
        case STAFF_TOOL_LIST_CONTRACTS: list_contracts(buf); break;
        case STAFF_TOOL_SET_CONTRACT: if (answered->outcome == STAFF_OUTCOME_REFUSED) refused(buf); else set_contract(buf); break;
        case STAFF_TOOL_SET_ROLE: if (answered->outcome == STAFF_OUTCOME_REFUSED) refused(buf); else set_role(buf); break;
        case STAFF_TOOL_APPROVE_SCHEDULE: if (answered->outcome == STAFF_OUTCOME_REFUSED) refused(buf); else approved(buf); break;
        default: rm_export(buf); break;
    }
}

static void bad_arguments(rm_buf *buf) {
    for (uint32_t index = 0; index < current->tail_bytes; index++) {
        unsigned char byte = current->tail[index];
        char shown = (byte < 0x20u || byte == 0x7Fu) ? '?' : (char)byte;
        rm_put(buf, &shown, 1);
    }
    rm_text(buf, "\n");
}

static bool is_ours(uint16_t tool) {
    switch (tool) {
        case STAFF_TOOL_LIST_CONTRACTS:
        case STAFF_TOOL_SET_CONTRACT:
        case STAFF_TOOL_SET_ROLE:
        case STAFF_TOOL_APPROVE_SCHEDULE:
        case STAFF_TOOL_EXPORT_SCHEDULE: return true;
        default: return false;
    }
}

void rm_render(rm_model *model, const rm_input *input) {
    const staff_answered_records *answered = input->answered;
    rm_buf buf = {.text = model->text, .used = 0, .cap = RM_TEXT_CAP};
    bool sound = answered->text_bytes == input->tail_bytes && is_ours(answered->call.ticket.tool) &&
                 answered->outcome <= STAFF_OUTCOME_BAD_ARGUMENTS;
    model->input = *input;
    current = &model->input;
    model->is_error = true;
    if (sound && answered->outcome == STAFF_OUTCOME_BAD_ARGUMENTS && input->tail_bytes > 0u) {
        bad_arguments(&buf);
    } else if (sound && outcome_fits(answered->call.ticket.tool, answered->outcome) && fields_hold()) {
        model->is_error = answered->outcome == STAFF_OUTCOME_REFUSED;
        body(&buf);
    } else {
        broken(&buf);
    }
    model->used = buf.used;
}
