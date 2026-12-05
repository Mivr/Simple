#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

uint32_t contracts_used(const contracts_book *book) {
    return book->n_contracts < CONTRACTS_CAP ? book->n_contracts : CONTRACTS_CAP;
}

uint32_t contracts_approvals_used(const contracts_book *book) {
    return book->n_approvals < CONTRACTS_APPROVALS_CAP ? book->n_approvals : CONTRACTS_APPROVALS_CAP;
}

bool contracts_day_ok(int32_t day) {
    return day >= STAFF_DAY_MIN && day <= STAFF_DAY_MAX;
}

bool contracts_month_ok(int32_t month_day) {
    return contracts_day_ok(month_day) && eutime_month_first(month_day) == month_day;
}

bool contracts_employed_kind(uint8_t kind) {
    return kind == STAFF_KIND_PART_TIME || kind == STAFF_KIND_FULL_TIME;
}

bool contracts_declared_kind(uint8_t kind) {
    return contracts_employed_kind(kind) || kind == STAFF_KIND_OWNER;
}

int32_t contracts_last_day(const staff_contract *contract) {
    return contract->end_day == 0 ? STAFF_DAY_MAX : contract->end_day;
}

bool contracts_covers(const staff_contract *contract, int32_t day) {
    return contract->start_day <= day && day <= contracts_last_day(contract);
}

bool contracts_summarised_on(const staff_contract *contract, int32_t day) {
    if (contract->reference_months == 0 || contract->reference_months > CONTRACTS_REFERENCE_MONTHS_MAX) return false;
    return contracts_month_ok(contract->period_start_day) && day >= contract->period_start_day;
}

const staff_contract *contracts_get(const contracts_book *book, uint16_t contract) {
    if (book == NULL || contract == 0 || contract > contracts_used(book)) return NULL;
    return &book->contract[contract - 1u];
}

size_t contracts_list(const contracts_book *book, const staff_contract **out, size_t cap) {
    uint32_t used;
    uint32_t index;
    if (book == NULL || out == NULL) return 0;
    used = contracts_used(book);
    for (index = 0; index < used && index < cap; index++) out[index] = &book->contract[index];
    return index;
}

const staff_contract *contracts_of(const contracts_book *book, uint32_t person, int32_t day) {
    const staff_contract *civil = NULL;
    uint32_t used;
    if (book == NULL || person == 0 || !contracts_day_ok(day)) return NULL;
    used = contracts_used(book);
    for (uint32_t index = 0; index < used; index++) {
        const staff_contract *record = &book->contract[index];
        if (record->person != person || !contracts_covers(record, day)) continue;
        if (contracts_declared_kind(record->kind)) return record;
        if (record->kind == STAFF_KIND_CIVIL && civil == NULL) civil = record;
    }
    return civil;
}

bool contracts_declared(const contracts_book *book, uint32_t person, int32_t day) {
    const staff_contract *record = contracts_of(book, person, day);
    return record != NULL && contracts_declared_kind(record->kind);
}

bool contracts_ever_declared(const contracts_book *book, uint32_t person) {
    uint32_t used = contracts_used(book);
    for (uint32_t index = 0; index < used; index++) {
        const staff_contract *record = &book->contract[index];
        if (record->person == person && contracts_declared_kind(record->kind)) return true;
    }
    return false;
}

uint8_t contracts_role_of(const contracts_book *book, uint8_t position) {
    if (book == NULL || position == 0 || position > CONTRACTS_ROLES_CAP) return STAFF_ROLE_NONE;
    return book->role[position - 1u].role;
}

uint32_t contracts_approval_at(const contracts_book *book, int32_t month_day) {
    uint32_t used = contracts_approvals_used(book);
    for (uint32_t index = 0; index < used; index++) {
        if (book->approval[index].month_day >= month_day) return index;
    }
    return used;
}

const staff_approval *contracts_approval_of(const contracts_book *book, int32_t month_day) {
    uint32_t index;
    if (book == NULL || !contracts_month_ok(month_day)) return NULL;
    index = contracts_approval_at(book, month_day);
    if (index >= contracts_approvals_used(book) || book->approval[index].month_day != month_day) return NULL;
    return &book->approval[index];
}

int32_t contracts_approved_on(const contracts_book *book, int32_t month_day) {
    const staff_approval *approval = contracts_approval_of(book, month_day);
    return approval == NULL ? 0 : book->approved_on[approval - book->approval];
}

uint32_t contracts_month_offset(const contracts_book *book, uint32_t approval) {
    uint32_t offset = 0;
    for (uint32_t index = 0; index < approval && index < CONTRACTS_APPROVALS_CAP; index++) {
        offset += book->approval[index].shifts;
    }
    return offset;
}

size_t contracts_approved_rows(const contracts_book *book, int32_t month_day, const contracts_rows_page *page) {
    const staff_approval *approval = contracts_approval_of(book, month_day);
    size_t offset;
    size_t written = 0;
    if (approval == NULL || page == NULL || page->rows == NULL) return 0;
    offset = contracts_month_offset(book, (uint32_t)(approval - book->approval));
    while (page->skip + written < approval->shifts && written < page->cap) {
        size_t row = offset + page->skip + written;
        if (row >= CONTRACTS_ROWS_CAP || row >= book->n_rows) break;
        page->rows[written] = &book->row[row];
        written++;
    }
    return written;
}

bool contracts_open_scene(contracts_scene *scene, const ev_view *view) {
    scene->book = contracts_read_book(view);
    scene->roster = contracts_read_roster(view);
    scene->people = contracts_read_people(view);
    return scene->book != NULL && scene->roster != NULL && scene->people != NULL;
}
