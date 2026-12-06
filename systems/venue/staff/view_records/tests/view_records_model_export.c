#include "systems/venue/staff/view_records/tests/view_records_model.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

typedef struct rm_world {
    contracts_world world;
    shifts_reader reader;
} rm_world;

static shifts_person_shift mine[SHIFTS_EVENTS_CAP];
static contracts_finding findings[RM_FINDINGS];
static size_t mine_count;

static rm_world make_world(void) {
    rm_world held;
    held.reader = (shifts_reader){.roster = rm_in()->roster, .calendar = rm_in()->calendar};
    held.world = (contracts_world){.book = rm_in()->book, .reader = &held.reader};
    return held;
}

static bool is_month_rule(uint8_t rule) {
    return rule == 12 || rule == 14 || rule == 15;
}

static void when(rm_buf *buf, const contracts_finding *finding) {
    contracts_range range = {finding->night, finding->night};
    if (is_month_rule(finding->rule)) {
        rm_month(buf, finding->night);
    } else if (finding->rule == 5 || finding->rule == 6) {
        const staff_contract *contract = contracts_of(rm_in()->book, finding->person, finding->night);
        contracts_range found;
        if (contract != NULL && contracts_period(contract, finding->night, &found)) range = found;
        rm_text(buf, "period ");
        rm_day(buf, range.from_day);
        rm_text(buf, " to ");
        rm_day(buf, range.to_day);
    } else {
        static const char *const names[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
        int32_t weekday = eutime_weekday(finding->night);
        rm_text(buf, names[weekday < 0 || weekday > 6 ? 0 : weekday]);
        rm_text(buf, " ");
        rm_day(buf, finding->night);
    }
    rm_text(buf, " (rule ");
    rm_number(buf, finding->rule);
    rm_text(buf, ")");
}

static size_t kept_blocking(int32_t month_day, uint32_t *broken) {
    rm_world held = make_world();
    contracts_range range = {month_day, eutime_month_next(month_day) - 1};
    contracts_found found = {.items = findings, .cap = RM_FINDINGS};
    size_t written = contracts_findings(&held.world, &range, &found);
    size_t kept = 0;
    uint32_t seen = 0;
    *broken = 0;
    for (size_t index = 0; index < written; index++) {
        uint8_t rule = findings[index].rule;
        bool blocking = (rule >= 1 && rule <= 5) || (rule >= 7 && rule <= 9);
        if (!blocking) continue;
        if ((seen & (1u << rule)) == 0u) (*broken)++;
        seen |= 1u << rule;
        findings[kept++] = findings[index];
    }
    return kept;
}

void rm_blocking(rm_buf *buf, int32_t month_day) {
    uint32_t broken = 0;
    size_t kept = kept_blocking(month_day, &broken);
    rm_world held = make_world();
    contracts_print print;
    if (kept > 0) {
        rm_text(buf, "Refused: the schedule of ");
        rm_month(buf, month_day);
        rm_text(buf, " breaks ");
        rm_count(buf, broken, "rule", "rules");
        rm_text(buf, "; nothing approved.\n");
        for (size_t index = 0; index < kept; index++) {
            rm_text(buf, "- ");
            rm_text(buf, rm_rule_word(findings[index].rule));
            rm_text(buf, " ");
            rm_person(buf, findings[index].person);
            rm_text(buf, " ");
            when(buf, &findings[index]);
            rm_text(buf, "\n");
        }
    } else if (!contracts_fingerprint(&held.world, month_day, &print)) {
        rm_text(buf, "Not approved: the change could not be recorded.\n");
    } else if (print.shifts == 0u) {
        rm_text(buf, "Refused: ");
        rm_month(buf, month_day);
        rm_text(buf, " has no planned shift of a declared person; nothing approved.\n");
    } else {
        rm_text(buf, "Not approved: the shifts changed while approving; call again.\n");
    }
}

void rm_row(rm_buf *buf, rm_page *page, const char *row) {
    size_t index = page->index++;
    if (index < page->offset) return;
    if (page->not_shown > 0 || buf->used + strlen(row) > RM_LIMIT) {
        page->not_shown++;
        return;
    }
    rm_text(buf, row);
    page->shown++;
}

static void csv(rm_buf *buf, const char *field, size_t length) {
    bool quote = false;
    for (size_t index = 0; index < length; index++) {
        if (field[index] == ';' || field[index] == '"' || field[index] == '\n' || field[index] == '\r') quote = true;
    }
    if (!quote) {
        rm_put(buf, field, length);
        return;
    }
    rm_text(buf, "\"");
    for (size_t index = 0; index < length; index++) {
        if (field[index] == '"') rm_text(buf, "\"");
        rm_put(buf, field + index, 1);
    }
    rm_text(buf, "\"");
}

static void csv_person(rm_buf *buf, uint32_t person) {
    const venue_people_people *people = rm_in()->people;
    bool known = person >= 1u && person <= PEOPLE_CAP && person <= people->n_people;
    size_t length = known ? rm_field(people->person[person - 1u].name, PEOPLE_NAME_MAX) : 0u;
    if (length == 0u) {
        rm_name(buf, person);
        return;
    }
    csv(buf, people->person[person - 1u].name, length);
}

static void csv_position(rm_buf *buf, uint8_t position) {
    const shifts_position *held = position >= 1u && position <= 32u ? &rm_in()->roster->position[position - 1u] : NULL;
    if (held == NULL || held->number != position) {
        rm_position(buf, position);
        return;
    }
    csv(buf, held->name, rm_field(held->name, 24));
}

static void contract_id(rm_buf *buf, uint32_t person, int32_t night) {
    const staff_contract *contract = contracts_of(rm_in()->book, person, night);
    if (contract != NULL) rm_number(buf, contract->contract);
}

static void minutes_of(rm_buf *buf, const contracts_minutes *minutes) {
    rm_hm(buf, minutes->worked);
    rm_text(buf, ";");
    rm_hm(buf, minutes->night);
    rm_text(buf, ";");
    rm_hm(buf, minutes->converted);
}

static char line[RM_ROW_CAP];
static rm_buf cell;

static rm_buf *start_row(void) {
    cell = (rm_buf){.text = line, .used = 0, .cap = sizeof line};
    return &cell;
}

static void finish_row(rm_buf *buf, rm_page *page) {
    line[cell.used] = 0;
    rm_row(buf, page, line);
}

static contracts_minutes minutes_for(uint32_t person, int32_t night, int64_t start_utc, int64_t end_utc) {
    const staff_contract *contract = contracts_of(rm_in()->book, person, night);
    contracts_minutes minutes = {0, 0, 0, 0};
    if (!contracts_shift_minutes(start_utc, end_utc, contract == NULL ? 0 : contract->break_minutes, &minutes)) minutes.worked = 0;
    return minutes;
}

static void approved_cell(const staff_schedule_row *row, int32_t approved_on) {
    rm_buf *out = start_row();
    int32_t night = eutime_night(row->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    contracts_minutes minutes = minutes_for(row->person, night, row->start_utc, row->end_utc);
    csv_person(out, row->person);
    rm_text(out, ";");
    contract_id(out, row->person, night);
    rm_text(out, ";");
    rm_day(out, night);
    rm_text(out, ";");
    rm_clock(out, row->start_utc);
    rm_text(out, ";");
    rm_clock(out, row->end_utc);
    rm_text(out, ";");
    csv_position(out, row->position);
    rm_text(out, ";");
    minutes_of(out, &minutes);
    rm_text(out, ";");
    if (approved_on != 0) rm_day(out, approved_on);
    rm_text(out, "\n");
}

static void schedule(rm_buf *buf, rm_page *page, int32_t month_day) {
    const staff_approval *approval = contracts_approval_of(rm_in()->book, month_day);
    rm_text(buf, "person;contract;date;start;end;position;worked;night;converted;approved_on\n");
    if (approval == NULL) {
        rm_text(buf, "not approved\n");
        return;
    }
    for (uint32_t skip = 0; skip < approval->shifts; skip++) {
        const staff_schedule_row *row = NULL;
        contracts_rows_page one = {.rows = &row, .skip = skip, .cap = 1};
        if (contracts_approved_rows(rm_in()->book, month_day, &one) != 1u) break;
        approved_cell(row, contracts_approved_on(rm_in()->book, month_day));
        finish_row(buf, page);
    }
}

static int compare(const void *left, const void *right) {
    const shifts_person_shift *first = left;
    const shifts_person_shift *second = right;
    if (first->shift.start_utc != second->shift.start_utc) return first->shift.start_utc < second->shift.start_utc ? -1 : 1;
    if (first->shift.position != second->shift.position) return first->shift.position < second->shift.position ? -1 : 1;
    if (first->shift.slot != second->shift.slot) return first->shift.slot < second->shift.slot ? -1 : 1;
    return memcmp(first->event.identity, second->event.identity, 16);
}

static void gather(uint32_t person, int32_t from_day, int32_t to_day) {
    rm_world held = make_world();
    int64_t from_utc = eutime_night_start_utc(from_day - 1, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t to_utc = eutime_night_start_utc(to_day + 2, VENUE_CALENDAR_UTC_OFFSET_S);
    static shifts_person_shift all[SHIFTS_EVENTS_CAP];
    shifts_query query = {.person = person, .from_utc = from_utc, .to_utc = to_utc};
    size_t found = shifts_of_person(&held.reader, &query, all, SHIFTS_EVENTS_CAP);
    mine_count = 0;
    for (size_t index = 0; index < found && index < SHIFTS_EVENTS_CAP; index++) {
        if (all[index].shift.start_utc >= from_utc && all[index].shift.start_utc < to_utc) mine[mine_count++] = all[index];
    }
    qsort(mine, mine_count, sizeof mine[0], compare);
}

static uint32_t next_roster_person(uint32_t after) {
    uint32_t best = 0;
    for (unsigned entry = 0; entry < SHIFTS_EVENTS_CAP; entry++) {
        const shifts_entry *held = &rm_in()->roster->event[entry];
        if (held->state == 0) continue;
        for (unsigned row = 0; row < held->n_rows && row < 16u; row++) {
            if (held->row[row].person > after && (best == 0 || held->row[row].person < best)) best = held->row[row].person;
        }
    }
    return best;
}

static void hours_cell(uint32_t person, const shifts_person_shift *item, int32_t night) {
    rm_buf *out = start_row();
    contracts_minutes minutes = minutes_for(person, night, item->shift.start_utc, item->shift.end_utc);
    csv_person(out, person);
    rm_text(out, ";");
    contract_id(out, person, night);
    rm_text(out, ";");
    rm_day(out, night);
    rm_text(out, ";");
    rm_clock(out, item->shift.start_utc);
    rm_text(out, ";");
    rm_clock(out, item->shift.end_utc);
    rm_text(out, (item->shift.flags & 2u) != 0u ? ";yes;" : ";planned;");
    minutes_of(out, &minutes);
    rm_text(out, "\n");
}

static void person_hours(rm_buf *buf, rm_page *page, uint32_t person, const contracts_range *days) {
    gather(person, days->from_day, days->to_day);
    for (size_t index = 0; index < mine_count; index++) {
        int32_t night = eutime_night(mine[index].event.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
        if (night < days->from_day || night > days->to_day) continue;
        if (!contracts_declared(rm_in()->book, person, night)) continue;
        hours_cell(person, &mine[index], night);
        finish_row(buf, page);
    }
}

static void hours_rows(rm_buf *buf, rm_page *page, int32_t from_day, int32_t to_day) {
    contracts_range days = {from_day, to_day};
    rm_text(buf, "person;contract;date;start;end;confirmed;worked;night;converted\n");
    for (uint32_t person = next_roster_person(0); person != 0; person = next_roster_person(person)) {
        person_hours(buf, page, person, &days);
    }
}

static bool declared_in(const staff_contract *contract, int32_t from_day, int32_t to_day) {
    if (contract->kind < 1 || contract->kind > 3 || contract->start_day > to_day) return false;
    return contract->end_day == 0 || contract->end_day >= from_day;
}

static uint32_t next_declared(uint32_t after, int32_t from_day, int32_t to_day) {
    uint32_t best = 0;
    uint32_t used = rm_in()->book->n_contracts < 64u ? rm_in()->book->n_contracts : 64u;
    for (uint32_t index = 0; index < used; index++) {
        const staff_contract *contract = &rm_in()->book->contract[index];
        if (!declared_in(contract, from_day, to_day) || contract->person <= after) continue;
        if (best == 0 || contract->person < best) best = contract->person;
    }
    return best;
}

static bool due(const contracts_finding *finding) {
    int32_t today = eutime_local_day(rm_in()->now, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t tonight = eutime_night(rm_in()->now, VENUE_CALENDAR_UTC_OFFSET_S);
    if (finding->rule == 13) return finding->night < tonight;
    if (finding->rule == 5 || finding->rule == 6) return finding->night < today;
    return true;
}

static void rule_names(rm_buf *buf, uint32_t person, const contracts_range *range) {
    rm_world held = make_world();
    contracts_found found = {.items = findings, .cap = RM_FINDINGS};
    size_t written = contracts_findings(&held.world, range, &found);
    uint32_t seen = 0;
    bool any = false;
    for (size_t index = 0; index < written; index++) {
        if (due(&findings[index]) && findings[index].person == person && findings[index].rule < 16) {
            seen |= 1u << findings[index].rule;
        }
    }
    for (unsigned rule = 1; rule < 16u; rule++) {
        if ((seen & (1u << rule)) == 0u) continue;
        if (any) rm_text(buf, " ");
        rm_text(buf, rm_rule_word((uint8_t)rule));
        any = true;
    }
}

static contracts_minutes period_sums(const staff_contract *contract, const contracts_range *range) {
    contracts_minutes sums = {0, 0, 0, 0};
    gather(contract->person, range->from_day, range->to_day);
    for (size_t index = 0; index < mine_count; index++) {
        int32_t night = eutime_night(mine[index].event.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
        contracts_minutes minutes;
        if (night < range->from_day || night > range->to_day) continue;
        if (contracts_of(rm_in()->book, contract->person, night) != contract) continue;
        if (!contracts_shift_minutes(mine[index].shift.start_utc, mine[index].shift.end_utc, contract->break_minutes, &minutes)) continue;
        sums.worked += minutes.worked;
        sums.night += minutes.night;
        sums.converted += minutes.converted;
    }
    return sums;
}

static void period_cell(const staff_contract *contract, const contracts_range *range) {
    int64_t norm = contracts_norm_minutes(contract, range->from_day, range->to_day);
    contracts_minutes sums = period_sums(contract, range);
    rm_buf *out = start_row();
    csv_person(out, contract->person);
    rm_text(out, ";");
    rm_number(out, contract->contract);
    rm_text(out, ";");
    rm_day(out, range->from_day);
    rm_text(out, ";");
    rm_day(out, range->to_day);
    rm_text(out, ";");
    rm_hm(out, norm);
    rm_text(out, ";");
    minutes_of(out, &sums);
    rm_text(out, ";");
    rm_hm(out, (int64_t)sums.converted - norm);
    rm_text(out, ";");
    rule_names(out, contract->person, range);
    rm_text(out, "\n");
}

static void contract_periods(rm_buf *buf, rm_page *page, const staff_contract *contract, const contracts_range *days) {
    int32_t day = days->from_day;
    int32_t last = contract->end_day == 0 ? 47481 : contract->end_day;
    contracts_range range;
    if (day < contract->start_day) day = contract->start_day;
    if (day < contract->period_start_day) day = contract->period_start_day;
    while (day <= days->to_day && day <= last) {
        if (!contracts_period(contract, day, &range) || range.to_day < day) return;
        period_cell(contract, &range);
        finish_row(buf, page);
        day = range.to_day + 1;
    }
}

static bool summarised(const staff_contract *contract, const contracts_range *days) {
    if (contract->kind != 1 && contract->kind != 2) return false;
    if (contract->reference_months == 0 || contract->start_day > days->to_day) return false;
    return contract->end_day == 0 || contract->end_day >= days->from_day;
}

static void periods(rm_buf *buf, rm_page *page, int32_t from_day, int32_t to_day) {
    static const char header[] = "person;contract;period_from;period_to;norm;worked;night;converted;difference;findings";
    uint32_t used = rm_in()->book->n_contracts < 64u ? rm_in()->book->n_contracts : 64u;
    uint32_t person = next_declared(0, from_day, to_day);
    contracts_range days = {from_day, to_day};
    if (page->not_shown == 0 && buf->used + sizeof header <= RM_LIMIT) {
        rm_text(buf, header);
        rm_text(buf, "\n");
    }
    for (; person != 0; person = next_declared(person, from_day, to_day)) {
        for (uint32_t index = 0; index < used; index++) {
            const staff_contract *contract = &rm_in()->book->contract[index];
            if (contract->person == person && summarised(contract, &days)) contract_periods(buf, page, contract, &days);
        }
    }
}

void rm_export(rm_buf *buf) {
    const staff_answered_records *answered = rm_in()->answered;
    rm_page page = {.offset = answered->offset};
    int32_t from_day = answered->month_day;
    int32_t to_day = eutime_month_next(from_day) - 1;
    if (answered->part == 1) {
        schedule(buf, &page, from_day);
    } else {
        hours_rows(buf, &page, from_day, to_day);
        periods(buf, &page, from_day, to_day);
    }
    if (page.not_shown == 0) return;
    rm_number(buf, page.not_shown);
    rm_text(buf, " more rows not shown; call again with offset ");
    rm_number(buf, page.offset + page.shown);
    rm_text(buf, ".\n");
}
