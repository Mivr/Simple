#include "tools/parity/cases/bank/bkcase_facts.h"

#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/money/sales/sales.h"

enum { FIRST_CORR = 900000, MILLISECONDS = 1000, SECONDS_PER_HOUR = 3600, SECONDS_PER_MINUTE = 60 };

static const ev_type_t *find_row(const ev_type_t *rows, size_t count, uint16_t type) {
    for (size_t index = 0; index < count; index++) {
        if (rows[index].id == type) {
            return &rows[index];
        }
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *row = find_row(cardpay_types, cardpay_n_types, type);
    row = row != NULL ? row : find_row(wallet_types, wallet_n_types, type);
    row = row != NULL ? row : find_row(sales_types, sales_n_types, type);
    return row != NULL ? row : find_row(invoices_types, invoices_n_types, type);
}

int64_t bkcase_local(const char *date, int32_t hour, int32_t minute) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) {
        return 0;
    }
    return eutime_local_to_utc(day, hour * SECONDS_PER_HOUR + minute * SECONDS_PER_MINUTE, CLUB_UTC_OFFSET_S);
}

bool bkcase_target_put(bkcase_target *target, uint16_t type, const void *payload, size_t size) {
    ev_t event;
    const ev_type_t *row = row_of(type);
    if (row == NULL || !ev_put(&event, row, payload, size)) {
        return false;
    }
    event.h.seq = dlog_next_seq(&target->log);
    event.h.corr = target->next_corr;
    event.h.mono_ms = (uint64_t)target->next_corr * MILLISECONDS;
    target->put_count++;
    return dlog_append(&target->log, &event) == DLOG_OK;
}

void bkcase_target_group(bkcase_target *target) {
    target->next_corr++;
}

bool bkcase_target_text(bkcase_target *target, uint16_t type, uint32_t owner, uint8_t field, const char *text) {
    core_str_t whole = core_str_from_cstr(text);
    size_t count = textparts_count(whole);
    for (size_t index = 0; index < count; index++) {
        textparts_part_t part;
        memset(&part, 0, sizeof part);
        if (!textparts_make(whole, index, &part)) {
            return false;
        }
        club_id_from_u32(part.owner, owner);
        part.field = field;
        if (!bkcase_target_put(target, type, &part, sizeof part)) {
            return false;
        }
    }
    return count > 0;
}

static bool keep_all(void *context, const ev_t *event) {
    (void)context;
    (void)event;
    return true;
}

static bool open_log(bkcase_target *target, ports_kfs_t files, core_str_t name) {
    static _Alignas(8) unsigned char buffer[DLOG_REC_BYTES * 8];
    uint64_t seen = 0;
    uint64_t torn = 0;
    memset(target, 0, sizeof *target);
    target->next_corr = FIRST_CORR;
    return dlog_open(&target->log, files, name, 1, buffer, sizeof buffer, keep_all, NULL, &seen, &torn) == DLOG_OK && torn == 0;
}

static bool append_story(bkcase_target *target) {
    return bkcase_facts_card(target) && bkcase_facts_wallet(target) && bkcase_facts_invoices(target);
}

bool bkcase_facts_append(ports_kfs_t files, core_str_t name, bkcase_facts_kind kind) {
    static bkcase_target target;
    if (!open_log(&target, files, name)) {
        return false;
    }
    if (kind == BKCASE_FACTS_STORY) {
        return append_story(&target);
    }
    if (kind == BKCASE_FACTS_BARE) {
        return bkcase_facts_bare(&target);
    }
    return kind == BKCASE_FACTS_MANY && bkcase_facts_payees(&target, BKCASE_MANY_PAYEES);
}
