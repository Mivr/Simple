#include "systems/money/money/view_money/tests/view_money_bench.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    AREA_BYTES = 4194304,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = MONEY_ANSWERED_MONEY_BYTES + MONEY_ANSWERED_TEXT_MAX + 16,
    MICROSECONDS = 1000000,
    NAME_BYTES = 56,
    UUID_BYTES = 36
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static money_sales_shared_state sales_state;
static money_venue_state venue_state;
static forecast_state forecast_instance_state;
static money_sales_shared_sales staged_sales;
static money_venue_venue staged_venue;
static forecast_nights staged_forecasts;
static int64_t now_us;
static bool holding;
static evtest_kit kit;

static const ev_instance shared[] = {
    {.module = &money_venue_module, .state = &venue_state, .state_bytes = sizeof venue_state},
    {.module = &money_sales_shared_module, .state = &sales_state, .state_bytes = sizeof sales_state},
};

static const ev_instance instances[] = {
    {.module = &view_money_module},
    {.module = &forecast_module, .state = &forecast_instance_state, .state_bytes = sizeof forecast_instance_state},
};

static const ev_subsystem subsystem = {.name = "money", .catalog = &money_catalog, .instances = instances,
                                       .instance_count = 2};

static void clear_staged(void) {
    memset(&staged_sales, 0, sizeof staged_sales);
    memset(&staged_venue, 0, sizeof staged_venue);
    memset(&staged_forecasts, 0, sizeof staged_forecasts);
    now_us = 0;
}

bool vmb_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &money_foreign,
                            .shared = shared, .shared_count = 2, .module = "money.view_money", .area = area,
                            .area_bytes = sizeof area, .system_number = 2};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    clear_staged();
    holding = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool vmb_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = vmb_open();
        return opened;
    }
    clear_staged();
    holding = false;
    return true;
}

const evtest *vmb_get(void) {
    return &kit.bench;
}

evtest_kit *vmb_kit(void) {
    return &kit;
}

money_sales_shared_sales *vmb_sales(void) {
    return &staged_sales;
}

money_venue_venue *vmb_venue(void) {
    return &staged_venue;
}

forecast_nights *vmb_forecasts(void) {
    return &staged_forecasts;
}

evtest_rc vmb_publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "money.sales_shared", &staged_sales, sizeof staged_sales);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.venue", &staged_venue, sizeof staged_venue);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "money.forecast", &staged_forecasts, sizeof staged_forecasts);
}

evtest_rc vmb_publish_venue(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_preset(&kit, "money.venue", &staged_venue, sizeof staged_venue);
}

void vmb_hold(bool hold) {
    holding = hold;
}

void vmb_set_now(int64_t seconds) {
    now_us = seconds * MICROSECONDS;
}

void vmb_set_time_us(int64_t time_us) {
    now_us = time_us;
}

int32_t vmb_night(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t vmb_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(vmb_night(date), hour * VMB_HOUR_S + minute * VMB_MINUTE_S, MONEY_VENUE_UTC_OFFSET_S);
}

int64_t vmb_night_start(const char *date) {
    return eutime_night_start_utc(vmb_night(date), MONEY_VENUE_UTC_OFFSET_S);
}

int64_t vmb_night_end(const char *date) {
    return eutime_night_start_utc(vmb_night(date) + 1, MONEY_VENUE_UTC_OFFSET_S);
}

money_sales_shared_night *vmb_record(int32_t night) {
    uint32_t place = 0;
    money_sales_shared_night *record;
    while (place < staged_sales.n_nights && staged_sales.nights[place].night < night) place++;
    if (place < staged_sales.n_nights && staged_sales.nights[place].night == night) return &staged_sales.nights[place];
    if (staged_sales.n_nights >= MONEY_SALES_SHARED_NIGHTS_CAP) return NULL;
    memmove(&staged_sales.nights[place + 1u], &staged_sales.nights[place],
            (size_t)(staged_sales.n_nights - place) * sizeof staged_sales.nights[0]);
    record = &staged_sales.nights[place];
    memset(record, 0, sizeof *record);
    record->night = night;
    staged_sales.n_nights++;
    return record;
}

bool vmb_receipts(int32_t night, const vmb_figures *figures) {
    money_sales_shared_night *record = vmb_record(night);
    if (record == NULL) return false;
    record->source = MONEY_SOURCE_RECEIPTS;
    record->bar_cents = figures->bar;
    record->door_cents = figures->door;
    record->other_reg_cents = figures->other_register;
    record->cash_cents = figures->cash;
    record->card_cents = figures->card;
    record->other_pay_cents = figures->other_payment;
    record->tip_cents = figures->tips;
    record->receipts = figures->receipts;
    record->refunds = figures->refunds;
    record->voided = figures->voided;
    record->open = figures->open;
    record->refused = figures->refused;
    record->open_cents = figures->open_cents;
    return true;
}

bool vmb_totals(int32_t night, int64_t bar_cents, int64_t door_cents) {
    money_sales_shared_night *record = vmb_record(night);
    if (record == NULL) return false;
    record->source = MONEY_SOURCE_TOTALS;
    record->bar_cents = bar_cents;
    record->door_cents = door_cents;
    return true;
}

void vmb_taken(int64_t up_to_utc) {
    staged_sales.taken_up_to_utc = up_to_utc;
}

static forecast_record *forecast_slot(int32_t night) {
    uint32_t place = 0;
    forecast_record *record;
    while (place < staged_forecasts.n_nights && staged_forecasts.record[place].night < night) place++;
    if (place < staged_forecasts.n_nights && staged_forecasts.record[place].night == night) {
        return &staged_forecasts.record[place];
    }
    if (staged_forecasts.n_nights >= FORECAST_CAP) return NULL;
    memmove(&staged_forecasts.record[place + 1u], &staged_forecasts.record[place],
            (size_t)(staged_forecasts.n_nights - place) * sizeof staged_forecasts.record[0]);
    record = &staged_forecasts.record[place];
    memset(record, 0, sizeof *record);
    record->night = night;
    staged_forecasts.n_nights++;
    return record;
}

bool vmb_forecast(const char *date, uint8_t source, int64_t made_utc, int64_t expected_cents) {
    forecast_record *record = forecast_slot(vmb_night(date));
    if (record == NULL) return false;
    record->source = source;
    record->made_utc = made_utc;
    record->expected_cents = expected_cents;
    return true;
}

bool vmb_forecast_parts(const char *date, uint8_t has, const int64_t parts[4]) {
    forecast_record *record = forecast_slot(vmb_night(date));
    if (record == NULL) return false;
    record->has = has;
    record->low_cents = parts[0];
    record->high_cents = parts[1];
    record->bar_cents = parts[2];
    record->door_cents = parts[3];
    return true;
}

static int hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return symbol - '0';
    if (symbol >= 'a' && symbol <= 'f') return symbol - 'a' + 10;
    if (symbol >= 'A' && symbol <= 'F') return symbol - 'A' + 10;
    return -1;
}

bool vmb_identity(const char *uuid, uint8_t identity[16]) {
    size_t place = 0;
    if (strlen(uuid) != UUID_BYTES) return false;
    for (size_t index = 0; index < 16u; index++) {
        if (place == 8u || place == 13u || place == 18u || place == 23u) place++;
        if (hex_value(uuid[place]) < 0 || hex_value(uuid[place + 1u]) < 0) return false;
        identity[index] = (uint8_t)(hex_value(uuid[place]) * 16 + hex_value(uuid[place + 1u]));
        place += 2u;
    }
    return true;
}

static money_venue_event *free_event(void) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        if (staged_venue.calendar.events[index].used == 0) return &staged_venue.calendar.events[index];
    }
    return NULL;
}

static void put_name(money_venue_event *entry, const char *name) {
    size_t length = strlen(name);
    memset(entry->name, 0, sizeof entry->name);
    memcpy(entry->name, name, length < NAME_BYTES ? length : NAME_BYTES);
}

bool vmb_event(const char *uuid, const char *date, int32_t start_hour, int32_t hours, const char *name) {
    money_venue_event *entry = free_event();
    if (entry == NULL) return false;
    memset(entry, 0, sizeof *entry);
    if (!vmb_identity(uuid, entry->core.event_id)) return false;
    entry->used = 1;
    entry->core.start_utc = vmb_local(date, start_hour, 0);
    entry->core.end_utc = entry->core.start_utc + (int64_t)hours * VMB_HOUR_S;
    entry->core.brand = 1;
    entry->core.status = 1;
    entry->core.kind = 1;
    put_name(entry, name);
    staged_venue.calendar.n_events++;
    return true;
}

bool vmb_event_status(const char *uuid, uint8_t status) {
    uint8_t identity[16];
    if (!vmb_identity(uuid, identity)) return false;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        money_venue_event *entry = &staged_venue.calendar.events[index];
        if (entry->used == 0 || memcmp(entry->core.event_id, identity, sizeof identity) != 0) continue;
        entry->core.status = status;
        return true;
    }
    return false;
}

bool vmb_draft(const char *uuid, const char *name) {
    money_venue_event *entry = free_event();
    if (entry == NULL) return false;
    memset(entry, 0, sizeof *entry);
    if (!vmb_identity(uuid, entry->core.event_id)) return false;
    entry->used = 1;
    put_name(entry, name);
    staged_venue.calendar.n_events++;
    return true;
}

money_answered_money vmb_answered(uint16_t tool, uint8_t outcome) {
    money_answered_money answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u,
                                                         .tool = tool, .caller = CALL_CALLER_PERSON},
                                              .starts = 0x0102030405060708u, .address = {.system = 2, .slot = 1}},
                                     .outcome = outcome};
    return answered;
}

money_answered_money vmb_get_night(const char *date) {
    money_answered_money answered = vmb_answered(MONEY_TOOL_GET_NIGHT_INCOME, MONEY_OUTCOME_READ);
    answered.night = vmb_night(date);
    return answered;
}

money_answered_money vmb_list(const char *from_date, const char *to_date, uint16_t offset) {
    money_answered_money answered = vmb_answered(MONEY_TOOL_LIST_INCOME, MONEY_OUTCOME_READ);
    answered.first_night = vmb_night(from_date);
    answered.last_night = vmb_night(to_date);
    answered.offset = offset;
    return answered;
}

money_answered_money vmb_set(uint8_t outcome, const char *date) {
    money_answered_money answered = vmb_answered(MONEY_TOOL_SET_NIGHT_FORECAST, outcome);
    answered.night = vmb_night(date);
    return answered;
}

evtest_rc vmb_deliver_bytes(const money_answered_money *answered, const unsigned char *tail, uint32_t length) {
    money_answered_money fixed = *answered;
    evtest_event event = {.kind = MONEY_ANSWERED_MONEY, .len = MONEY_ANSWERED_MONEY_BYTES + length, .payload = sent,
                          .time_us = now_us, .stored = true};
    evtest_rc result = holding ? EVTEST_OK : vmb_publish();
    if (result != EVTEST_OK || length > VMB_TEXT_MAX) return result != EVTEST_OK ? result : EVTEST_ARG;
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc vmb_deliver(const money_answered_money *answered, const char *tail) {
    return vmb_deliver_bytes(answered, (const unsigned char *)tail, (uint32_t)strlen(tail));
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x1122334455667788u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool vmb_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != MONEY_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

bool vmb_shows(const money_answered_money *answered) {
    core_str_t text;
    bool is_error = false;
    if (vmb_deliver(answered, "") != EVTEST_OK) return false;
    return vmb_rendered(&text, &is_error);
}

const char *vmb_text(void) {
    return rendered;
}

size_t vmb_text_bytes(void) {
    return strlen(rendered);
}

bool vmb_is_error(void) {
    core_str_t text;
    bool is_error = false;
    return vmb_rendered(&text, &is_error) && is_error;
}

bool vmb_text_is(const char *expected) {
    core_str_t text;
    bool is_error = false;
    if (!vmb_rendered(&text, &is_error)) return false;
    return text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

bool vmb_payload_is(const unsigned char *payload, uint32_t bytes, const vmb_reply *reply, core_str_t text) {
    core_str_t shown;
    bool is_error = false;
    if (!render_payload(payload, bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != text.len) return false;
    return text.len == 0u || memcmp(shown.ptr, text.ptr, text.len) == 0;
}

bool vmb_reply_is(const money_answered_money *answered, const char *tail, const vmb_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (vmb_deliver(answered, tail) != EVTEST_OK || !vmb_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

const char *vmb_run(const money_answered_money *answered, bool *is_error) {
    core_str_t text;
    *is_error = false;
    if (vmb_deliver(answered, "") != EVTEST_OK || !vmb_rendered(&text, is_error)) return "(no reply)";
    return rendered;
}

size_t vmb_lines_starting(const char *prefix) {
    size_t count = 0;
    size_t length = strlen(prefix);
    const char *line = rendered;
    while (line != NULL && *line != '\0') {
        if (strncmp(line, prefix, length) == 0) count++;
        line = strchr(line, '\n');
        if (line != NULL) line++;
    }
    return count;
}

bool vmb_has(const char *part) {
    return strstr(rendered, part) != NULL;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vmb_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    vmb_direct_run *run = out->host;
    run->commits++;
}

void vmb_direct(const money_answered_money *answered, const char *tail, uint32_t tail_bytes, vmb_direct_run *run) {
    ev_view_read reads[3] = {{.state = &staged_sales, .bytes = sizeof staged_sales},
                             {.state = &staged_venue, .bytes = sizeof staged_venue},
                             {.state = &staged_forecasts, .bytes = sizeof staged_forecasts}};
    uint32_t read_count = 3u - (run->reads_missing > 3u ? 3u : run->reads_missing);
    uint32_t reads_missing = run->reads_missing;
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads,
                    .read_count = read_count};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run};
    unsigned char payload[MONEY_ANSWERED_MONEY_BYTES];
    ev_head head = {.len = MONEY_ANSWERED_MONEY_BYTES + tail_bytes, .kind = MONEY_ANSWERED_MONEY, .seq = 1,
                    .time_us = now_us};
    memcpy(payload, answered, sizeof payload);
    memset(run, 0, sizeof *run);
    run->reads_missing = reads_missing;
    view_money_module.handlers[0].handle(&view, &head, payload, &out);
}

bool vmb_direct_text(const vmb_direct_run *run, core_str_t *text, bool *is_error) {
    return run->reserves == 1u && run->commits == 1u && run->reserved_kind == MONEY_CALL_REPLY &&
           render_payload(run->bytes, run->reserved_bytes, text, is_error);
}

bool vmb_example_week(void) {
    static const vmb_figures friday = {.bar = 101050, .door = 31000, .cash = 40000, .card = 95810, .tips = 3760,
                                       .receipts = 118, .voided = 2};
    static const vmb_figures saturday = {.bar = 118040, .door = 34000, .cash = 41000, .card = 115320, .tips = 4280,
                                         .receipts = 131, .voided = 3, .open = 2, .open_cents = 1850};
    static const int64_t saturday_parts[4] = {110000, 170000, 105000, 35000};
    int64_t made = vmb_local("2026-12-01", 11, 30);
    return vmb_receipts(vmb_night("2026-12-04"), &friday) && vmb_receipts(vmb_night("2026-12-05"), &saturday) &&
           vmb_event("8a0c2f6e-51d3-4b7a-8e19-6c4d2b9f0a37", "2026-12-04", 22, 6, "Friday Session") &&
           vmb_event("3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10", "2026-12-05", 23, 7, "Deep Frequencies") &&
           vmb_event("c7d94e21-0b6a-4f58-a3e2-91f05d8b6c4a", "2026-12-10", 21, 5, "Vinyl Thursday") &&
           vmb_forecast("2026-12-04", MONEY_FORECAST_IMPORT, made, 120000) &&
           vmb_forecast("2026-12-05", MONEY_FORECAST_IMPORT, made, 140000) &&
           vmb_forecast_parts("2026-12-05", FORECAST_PART_LOW | FORECAST_PART_HIGH | FORECAST_PART_BAR | FORECAST_PART_DOOR,
                              saturday_parts) &&
           vmb_forecast("2026-12-10", MONEY_FORECAST_IMPORT, made, 60000);
}
