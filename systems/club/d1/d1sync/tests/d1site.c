#include <string.h>

#include "systems/club/d1/d1sync/tests/d1fx.h"

static const char k_brand_name[] = "Invented Club";
static const char k_brand_url[] = "https://club.example/events";
void dfx_id(uint8_t tag, uint8_t id_bytes[16]) {
    memset(id_bytes, 0, 16);
    id_bytes[0] = 0x5A;
    id_bytes[1] = tag;
    id_bytes[6] = 0x40;
    id_bytes[8] = 0x80;
    id_bytes[15] = (uint8_t)(tag ^ 0x3Cu);
}

dfx_row_t *dfx_find(uint8_t tag) {
    uint8_t id_bytes[16];
    size_t index;
    dfx_id(tag, id_bytes);
    for (index = 0; index < dfx_site.n_rows; index++) {
        if (memcmp(dfx_site.rows[index].core.id, id_bytes, 16) == 0 && !dfx_site.rows[index].gone) {
            return &dfx_site.rows[index];
        }
    }
    return NULL;
}

dfx_row_t *dfx_row(uint8_t tag, int64_t updated_utc) {
    dfx_row_t *row;
    if (dfx_site.n_rows >= DFX_ROWS_CAP) return NULL;
    row = &dfx_site.rows[dfx_site.n_rows++];
    memset(row, 0, sizeof *row);
    dfx_id(tag, row->core.id);
    dfx_id(200, row->core.event);
    row->core.table[0] = 'T';
    row->core.table[1] = (char)('A' + (char)(tag % 26u));
    row->core.created_utc = updated_utc;
    row->core.updated_utc = updated_utc;
    row->core.arrival_min = DFX_ARRIVAL;
    row->core.party = DFX_PARTY;
    row->core.status = RESV_ACTIVE;
    row->updated_ms = updated_utc * 1000;
    return row;
}

void dfx_event(uint8_t tag) {
    cal_event_core_t *core;
    if (dfx_site.n_events >= DFX_EVENTS_CAP) return;
    core = &dfx_site.events[dfx_site.n_events++];
    memset(core, 0, sizeof *core);
    dfx_id(tag, core->id);
    core->start_utc = DFX_EVENT_START;
    core->end_utc = DFX_EVENT_END;
    core->brand = 1;
    core->status = 1;
}

void dfx_series(uint8_t tag) {
    cal_series_t *series;
    if (dfx_site.n_series >= DFX_SERIES_CAP) return;
    series = &dfx_site.series[dfx_site.n_series++];
    memset(series, 0, sizeof *series);
    dfx_id(tag, series->id);
    memcpy(series->name, "Invented Series", 15);
}

bool dfx_request_party(uint8_t tag, uint8_t party, int64_t at_utc) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    dfx_id(tag, request.resv);
    request.at_utc = at_utc;
    request.kind = RESV_UPDATE;
    request.fields = RESV_F_PARTY;
    request.party = party;
    return dfx_command(RESV_REQUEST, &request, sizeof request) == HUB_OK;
}

void dfx_put_row(const dfx_row_t *row) {
    resv_core_t core = row->core;
    core.updated_utc = row->updated_ms / 1000;
    (void)dfx_command(RESV_PUT, &core, sizeof core);
}

bool dfx_mirror(uint8_t tag, int64_t updated_utc) {
    dfx_row_t *row = dfx_row(tag, updated_utc);
    if (row == NULL) return false;
    dfx_put_row(row);
    return true;
}

static void put_brand(void) {
    cal_brand_t brand;
    memset(&brand, 0, sizeof brand);
    brand.brand = 1;
    memcpy(brand.name, k_brand_name, sizeof k_brand_name - 1u);
    memcpy(brand.url_base, k_brand_url, sizeof k_brand_url - 1u);
    (void)dfx_command(CAL_PUT_BRAND, &brand, sizeof brand);
}

bool dfx_calendar_event(uint8_t tag) {
    dfx_event(tag);
    put_brand();
    return dfx_command(CAL_PUT_EVENT, &dfx_site.events[dfx_site.n_events - 1u],
                       sizeof dfx_site.events[0]) == HUB_OK;
}


size_t dfx_calls_between(uint16_t operation, int64_t from_utc, int64_t to_utc) {
    size_t index, count = 0;
    for (index = 0; index < dfx_site.n_calls; index++) {
        const dfx_call_t *call = &dfx_site.calls[index];
        if (operation != 0 && call->operation != operation) continue;
        if (call->at_utc >= from_utc && call->at_utc < to_utc) count++;
    }
    return count;
}

size_t dfx_calls(uint16_t operation) {
    return dfx_calls_between(operation, INT64_MIN, INT64_MAX);
}

size_t dfx_most_in_window(int64_t window_s) {
    size_t index, most = 0;
    for (index = 0; index < dfx_site.n_calls; index++) {
        int64_t from = dfx_site.calls[index].at_utc;
        size_t count = dfx_calls_between(0, from, from + window_s);
        if (count > most) most = count;
    }
    return most;
}

const dfx_call_t *dfx_call_at(size_t index) {
    return index < dfx_site.n_calls ? &dfx_site.calls[index] : NULL;
}

const dfx_call_t *dfx_last_call(void) {
    return dfx_site.n_calls == 0 ? NULL : &dfx_site.calls[dfx_site.n_calls - 1u];
}

bool dfx_quiet(void) {
    return dfx_stats.d1_facts == 0 && dfx_stats.max_tick_events <= D1SYNC_TICK_MAX_EMIT &&
           dfx_stats.max_done_events <= D1SYNC_DONE_MAX_EMIT && dfx_stats.failed_runs == 0 &&
           dfx_stats.lost_signals == 0 && dfx_stats.rejections == 0;
}
