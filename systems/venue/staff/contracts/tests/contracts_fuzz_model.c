#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_fuzz.h"

fuzz_model fuzz_state;
static uint32_t checked_made = UINT32_MAX;

void fuzz_forget_checked(void) {
    checked_made = UINT32_MAX;
}

enum { FIRST_DAY = 10957, LAST_DAY = 47481, HOUR_S = 3600, DAY_LIMIT_S = 86400 };

void contracts_fuzz_require(bool holds) {
    if (!holds) __builtin_trap();
}

void fuzz_model_reset(void) {
    memset(&fuzz_state, 0, sizeof fuzz_state);
    fuzz_forget_checked();
}

static int64_t civil_day_of_month_start(int64_t day) {
    int64_t shifted = day + 719468;
    int64_t era = shifted / 146097;
    int64_t day_of_era = shifted - era * 146097;
    int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_part = (5 * day_of_year + 2) / 153;
    return day_of_year - (153 * month_part + 2) / 5 + 1;
}

bool fuzz_month_ok(int32_t day) {
    return day >= FIRST_DAY && day <= LAST_DAY && civil_day_of_month_start(day) == 1;
}

static bool day_in_range(int32_t day) {
    return day >= FIRST_DAY && day <= LAST_DAY;
}

static bool optional_day(int32_t day) {
    return day == 0 || day_in_range(day);
}

static bool hours_ok(const staff_contract *contract) {
    if (contract->kind == STAFF_KIND_PART_TIME) return contract->daily_minutes >= 60 && contract->daily_minutes <= 479;
    if (contract->kind == STAFF_KIND_FULL_TIME) return contract->daily_minutes == 480;
    return contract->daily_minutes == 0;
}

static bool reference_ok(const staff_contract *contract) {
    if (contract->reference_months > 4) return false;
    if (contract->reference_months == 0) return contract->period_start_day == 0;
    if (contract->kind != STAFF_KIND_PART_TIME && contract->kind != STAFF_KIND_FULL_TIME) return false;
    return fuzz_month_ok(contract->period_start_day);
}

static bool fields_ok(const staff_contract *contract) {
    uint8_t zero[7] = {0};
    if (contract->kind < 1 || contract->kind > 4 || !hours_ok(contract) || !reference_ok(contract)) return false;
    return contract->break_minutes <= 60 && (contract->flags & ~1u) == 0 && memcmp(contract->reserved, zero, 7) == 0;
}

static bool dates_ok(const staff_contract *contract) {
    if (!day_in_range(contract->start_day) || !optional_day(contract->end_day)) return false;
    if (contract->end_day != 0 && contract->end_day < contract->start_day) return false;
    return optional_day(contract->register_day) && optional_day(contract->medical_day);
}

static bool contract_fact_ok(const staff_contract *contract) {
    if (!fields_ok(contract) || !dates_ok(contract) || contract->person == 0) return false;
    return contract->contract >= 1 && contract->contract <= fuzz_state.n_contracts + 1u &&
           contract->contract <= FUZZ_CONTRACTS;
}

static void fold_contract(const staff_contract *contract) {
    fuzz_contract *held;
    if (!contract_fact_ok(contract)) {
        fuzz_state.n_rejected++;
        return;
    }
    held = &fuzz_state.contract[contract->contract - 1u];
    *held = (fuzz_contract){contract->contract, contract->kind, contract->reference_months, contract->person,
                            contract->start_day, contract->end_day, contract->daily_minutes, contract->break_minutes,
                            contract->flags, contract->register_day, contract->medical_day,
                            contract->period_start_day, contract->position};
    if (contract->contract > fuzz_state.n_contracts) fuzz_state.n_contracts = contract->contract;
}

static void fold_role(const staff_role *role) {
    uint8_t zero[6] = {0};
    if (role->position == 0 || role->position > FUZZ_ROLES || role->role > 2 || memcmp(role->reserved, zero, 6) != 0) {
        fuzz_state.n_rejected++;
        return;
    }
    fuzz_state.role[role->position] = role->role;
}

bool fuzz_row_ok(const fuzz_row *row) {
    if (row->start < 0 || row->end <= row->start) return false;
    return row->end - row->start <= DAY_LIMIT_S && row->position != 0;
}

fuzz_row fuzz_row_of(const staff_schedule_row *row) {
    fuzz_row copy = {row->start_utc, row->end_utc, row->person, row->event_first, row->position, row->slot};
    return copy;
}

static bool rows_clean(const staff_schedule_row *rows, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        fuzz_row row = fuzz_row_of(&rows[index]);
        if (!fuzz_row_ok(&row) || rows[index].reserved != 0 || rows[index].reserved_tail != 0) return false;
    }
    return true;
}

static bool same_row(const fuzz_row *left, const fuzz_row *right) {
    return left->start == right->start && left->end == right->end && left->person == right->person &&
           left->event_first == right->event_first && left->position == right->position && left->slot == right->slot;
}

static void restart_staging(int32_t month) {
    memset(fuzz_state.staging, 0, sizeof fuzz_state.staging);
    fuzz_state.n_staged = 0;
    fuzz_state.staging_month = month;
}

static bool already_staged(const staff_planned *planned, const staff_schedule_row *rows) {
    if (fuzz_state.staging_month != planned->month_day) return false;
    if ((uint32_t)planned->index + planned->row_count > fuzz_state.n_staged) return false;
    for (uint32_t index = 0; index < planned->row_count; index++) {
        fuzz_row row = fuzz_row_of(&rows[index]);
        if (!same_row(&fuzz_state.staging[planned->index + index], &row)) return false;
    }
    return true;
}

static bool planned_shape_ok(const staff_planned *planned, uint32_t len) {
    if (planned->row_count < 1 || planned->row_count > FUZZ_BATCH) return false;
    if (len - sizeof *planned != planned->row_count * 32u || !fuzz_month_ok(planned->month_day)) return false;
    return (uint32_t)planned->index + planned->row_count <= FUZZ_STAGING;
}

static void append_staging(const staff_planned *planned, const staff_schedule_row *rows) {
    for (uint32_t index = 0; index < planned->row_count; index++) {
        fuzz_state.staging[planned->index + index] = fuzz_row_of(&rows[index]);
    }
    fuzz_state.n_staged += planned->row_count;
}

static void fold_planned(const unsigned char *bytes, uint32_t len) {
    staff_planned planned;
    staff_schedule_row rows[FUZZ_BATCH];
    memcpy(&planned, bytes, sizeof planned);
    if (!planned_shape_ok(&planned, len)) {
        fuzz_state.n_rejected++;
        return;
    }
    memcpy(rows, bytes + sizeof planned, planned.row_count * sizeof rows[0]);
    if (!rows_clean(rows, planned.row_count)) {
        fuzz_state.n_rejected++;
        return;
    }
    if (planned.index == 0) restart_staging(planned.month_day);
    if (fuzz_state.staging_month == planned.month_day && planned.index == fuzz_state.n_staged) {
        append_staging(&planned, rows);
    } else if (!already_staged(&planned, rows)) {
        fuzz_state.n_rejected++;
    }
}

static int approval_slot(int32_t month) {
    uint32_t slot = 0;
    while (slot < fuzz_state.n_approvals && fuzz_state.approval[slot].month < month) slot++;
    return (int)slot;
}

static uint32_t rows_before(uint32_t slot) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < slot; index++) total += fuzz_state.approval[index].shifts;
    return total;
}

static bool approval_fits(const staff_approval *approval, int slot) {
    bool held = (uint32_t)slot < fuzz_state.n_approvals && fuzz_state.approval[slot].month == approval->month_day;
    uint32_t replaced = held ? fuzz_state.approval[slot].shifts : 0;
    if (fuzz_state.staging_month != approval->month_day || fuzz_state.n_staged != approval->shifts) return false;
    if (fuzz_state.n_staged == 0 || fuzz_state.n_staged > FUZZ_STAGING) return false;
    if (!held && fuzz_state.n_approvals >= FUZZ_APPROVALS) return false;
    if (replaced > fuzz_state.n_rows) return false;
    return (uint64_t)fuzz_state.n_rows - replaced + fuzz_state.n_staged <= FUZZ_ROWS;
}

static void place_approval(const staff_approval *approval, int slot, int32_t day) {
    bool held = (uint32_t)slot < fuzz_state.n_approvals && fuzz_state.approval[slot].month == approval->month_day;
    uint32_t offset = rows_before((uint32_t)slot);
    fuzz_approval record = {approval->month_day, approval->person, approval->shifts, approval->minutes,
                            approval->hash, approval->late, day};
    if (held) {
        uint32_t count = fuzz_state.approval[slot].shifts;
        memmove(&fuzz_state.row[offset], &fuzz_state.row[offset + count],
                (fuzz_state.n_rows - offset - count) * sizeof fuzz_state.row[0]);
        memset(&fuzz_state.row[fuzz_state.n_rows - count], 0, count * sizeof fuzz_state.row[0]);
        fuzz_state.n_rows -= count;
        fuzz_state.approval[slot] = record;
    } else {
        memmove(&fuzz_state.approval[slot + 1], &fuzz_state.approval[slot],
                (fuzz_state.n_approvals - (uint32_t)slot) * sizeof fuzz_state.approval[0]);
        fuzz_state.approval[slot] = record;
        fuzz_state.n_approvals++;
    }
    memmove(&fuzz_state.row[offset + fuzz_state.n_staged], &fuzz_state.row[offset],
            (fuzz_state.n_rows - offset) * sizeof fuzz_state.row[0]);
    memcpy(&fuzz_state.row[offset], fuzz_state.staging, fuzz_state.n_staged * sizeof fuzz_state.row[0]);
    fuzz_state.n_rows += fuzz_state.n_staged;
}

static bool approval_fact_ok(const staff_approval *approval) {
    uint8_t zero[7] = {0};
    if (approval->person == 0 || approval->late > 1 || !fuzz_month_ok(approval->month_day)) return false;
    return memcmp(approval->reserved, zero, 7) == 0;
}

static bool same_approval(const staff_approval *approval, int slot, int32_t day) {
    const fuzz_approval *held = &fuzz_state.approval[slot];
    if ((uint32_t)slot >= fuzz_state.n_approvals || held->month != approval->month_day || held->day != day) return false;
    return held->person == approval->person && held->shifts == approval->shifts &&
           held->minutes == approval->minutes && held->hash == approval->hash && held->late == approval->late;
}

static int32_t day_of(int64_t time_us) {
    if (time_us <= 0) return 0;
    return eutime_local_day(time_us / 1000000, 7200);
}

static void fold_approved(const staff_approval *approval, int64_t time_us) {
    int slot;
    if (!approval_fact_ok(approval)) {
        fuzz_state.n_rejected++;
        return;
    }
    slot = approval_slot(approval->month_day);
    if (same_approval(approval, slot, day_of(time_us))) return;
    if (!approval_fits(approval, slot)) {
        fuzz_state.n_rejected++;
        return;
    }
    place_approval(approval, slot, day_of(time_us));
    fuzz_state.n_made++;
    restart_staging(0);
}

static void fold_contract_bytes(const unsigned char *bytes, uint32_t len) {
    staff_contract contract;
    if (len < sizeof contract) return;
    memcpy(&contract, bytes, sizeof contract);
    fold_contract(&contract);
}

static void fold_role_bytes(const unsigned char *bytes, uint32_t len) {
    staff_role role;
    if (len < sizeof role) return;
    memcpy(&role, bytes, sizeof role);
    fold_role(&role);
}

static void fold_approved_bytes(const unsigned char *bytes, uint32_t len, int64_t time_us) {
    staff_approval approval;
    if (len < sizeof approval) return;
    memcpy(&approval, bytes, sizeof approval);
    fold_approved(&approval, time_us);
}

void fuzz_model_fold(uint16_t kind, const unsigned char *bytes, uint32_t len, int64_t time_us) {
    switch (kind) {
    case STAFF_CONTRACTS_CONTRACT_SET: fold_contract_bytes(bytes, len); break;
    case STAFF_CONTRACTS_ROLE_SET: fold_role_bytes(bytes, len); break;
    case STAFF_CONTRACTS_PLANNED_SET:
        if (len >= sizeof(staff_planned)) fold_planned(bytes, len);
        break;
    case STAFF_CONTRACTS_APPROVED: fold_approved_bytes(bytes, len, time_us); break;
    case STAFF_CONTRACTS_REJECTED:
        if (len >= sizeof(staff_contract_refusal)) fuzz_state.n_rejected++;
        break;
    default: break;
    }
}

uint64_t fuzz_hash(const staff_schedule_row *rows, uint32_t count) {
    uint64_t hash = 14695981039346656037u;
    for (uint32_t index = 0; index < count; index++) {
        uint64_t parts[5] = {(uint64_t)rows[index].start_utc, (uint64_t)rows[index].end_utc, rows[index].person,
                             rows[index].position, rows[index].slot};
        unsigned widths[5] = {8, 8, 4, 1, 1};
        for (unsigned part = 0; part < 5; part++) {
            for (unsigned byte = 0; byte < widths[part]; byte++) {
                hash = (hash ^ (uint8_t)(parts[part] >> (8 * byte))) * 1099511628211u;
            }
        }
    }
    return hash;
}

static bool contract_head_equal(const fuzz_contract *model, const staff_contract *book) {
    return model->number == book->contract && model->kind == book->kind && model->reference == book->reference_months &&
           model->person == book->person && model->daily == book->daily_minutes;
}

static bool contract_dates_equal(const fuzz_contract *model, const staff_contract *book) {
    return model->start == book->start_day && model->end == book->end_day && model->registered == book->register_day &&
           model->medical == book->medical_day && model->period == book->period_start_day;
}

static bool contracts_equal(const fuzz_contract *model, const staff_contract *book) {
    return contract_head_equal(model, book) && contract_dates_equal(model, book) &&
           model->spare_break == book->break_minutes && model->flags == book->flags &&
           model->position == book->position;
}

static bool approvals_equal(const fuzz_approval *model, const contracts_book *book, uint32_t index) {
    const staff_approval *held = &book->approval[index];
    return model->month == held->month_day && model->person == held->person && model->shifts == held->shifts &&
           model->minutes == held->minutes && model->hash == held->hash && model->late == held->late &&
           model->day == book->approved_on[index];
}

static bool rows_equal(const fuzz_row *model, const staff_schedule_row *book) {
    fuzz_row seen = fuzz_row_of(book);
    return same_row(model, &seen) && book->reserved == 0 && book->reserved_tail == 0;
}

static bool counts_match(const contracts_book *book) {
    return book->n_contracts == fuzz_state.n_contracts && book->n_approvals == fuzz_state.n_approvals &&
           book->n_rows == fuzz_state.n_rows && book->n_staged == fuzz_state.n_staged &&
           book->staging_month == fuzz_state.staging_month && book->n_rejected == fuzz_state.n_rejected &&
           book->n_approvals_made == fuzz_state.n_made;
}

static bool tables_match(const contracts_book *book) {
    for (uint32_t index = 0; index < FUZZ_CONTRACTS; index++) {
        if (!contracts_equal(&fuzz_state.contract[index], &book->contract[index])) return false;
    }
    for (uint32_t position = 1; position <= FUZZ_ROLES; position++) {
        if (fuzz_state.role[position] != book->role[position - 1u].role) return false;
    }
    for (uint32_t index = 0; index < FUZZ_APPROVALS; index++) {
        if (!approvals_equal(&fuzz_state.approval[index], book, index)) return false;
    }
    return true;
}


static uint32_t rows_to_compare(void) {
    uint32_t wanted = fuzz_state.n_rows + FUZZ_BATCH < FUZZ_ROWS ? fuzz_state.n_rows + FUZZ_BATCH : FUZZ_ROWS;
    if (checked_made != fuzz_state.n_made) {
        checked_made = fuzz_state.n_made;
        return wanted;
    }
    return wanted < 300 ? wanted : 300;
}

static bool lists_match(const contracts_book *book) {
    uint32_t rows = rows_to_compare();
    uint32_t staged = fuzz_state.n_staged + FUZZ_BATCH < FUZZ_STAGING ? fuzz_state.n_staged + FUZZ_BATCH : FUZZ_STAGING;
    for (uint32_t index = 0; index < rows; index++) {
        if (!rows_equal(&fuzz_state.row[index], &book->row[index])) return false;
    }
    for (uint32_t index = 0; index < staged; index++) {
        if (!rows_equal(&fuzz_state.staging[index], &book->staging[index])) return false;
    }
    return true;
}

bool fuzz_model_matches(void) {
    const contracts_book *book = contracts_bench_book();
    return counts_match(book) && tables_match(book) && lists_match(book);
}
