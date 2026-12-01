#include "systems/club/staff/contracts/tests/cfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { HUB_MEMORY = 4194304, LOG_CAP = 16384, SIGNALS_CAP = 256, MODULES = 6, BRAND = 1, EVENT_MARK = 0xE7 };

static hub_t g_hub, g_replay;
static _Alignas(64) unsigned char g_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[LOG_CAP];
static ev_t g_signals[SIGNALS_CAP];
static hub_memlog_t g_log;
static fiscal_slice_t g_fiscal;
static const club_module_t *const g_modules[MODULES] = {&cal_module,   &people_module, &shifts_module,
                                                        &sales_module, &alerts_module, &contracts_module};

static const ev_type_t *row_in(const ev_type_t *rows, size_t count, uint16_t type) {
    size_t row;
    for (row = 0; row < count; row++) {
        if (rows[row].id == type) return &rows[row];
    }
    return NULL;
}

static const ev_type_t *any_row(uint16_t type) {
    const ev_type_t *row = row_in(contracts_types, contracts_n_types, type);
    if (row == NULL) row = row_in(shifts_types, shifts_n_types, type);
    if (row == NULL) row = row_in(cal_types, cal_n_types, type);
    if (row == NULL) row = row_in(sales_types, sales_n_types, type);
    if (row == NULL) row = row_in(club_root_types, club_root_n_types, type);
    if (row == NULL) row = row_in(fiscal_types, fiscal_n_types, type);
    if (row == NULL) row = people_type(type);
    return row;
}

ev_t cfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, any_row(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    event.h.corr = 7;
    event.h.mono_ms = 900;
    return event;
}

static hub_rc_t open_hub(hub_t *hub, unsigned char *memory) {
    hub_report_t report;
    if (hub_memory_bytes(g_modules, MODULES) > HUB_MEMORY) return HUB_E_MEMORY;
    return hub_open(hub, g_modules, MODULES, memory, HUB_MEMORY, &report);
}

static unsigned run(const ev_t *command) {
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    if (hub_run(&g_hub, command, &out, &ran) != HUB_OK) return 0;
    return ran.facts;
}

unsigned cfx_send(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = cfx_ev(type, payload, bytes);
    return run(&command);
}

const ev_t *cfx_last(void) {
    return g_log.n_facts == 0 ? NULL : &g_facts[g_log.n_facts - 1u];
}

size_t cfx_logged_facts(void) {
    return g_log.n_facts;
}

const ev_t *cfx_logged(size_t index) {
    return index < g_log.n_facts ? &g_facts[index] : NULL;
}

static bool brand_ready(void) {
    cal_brand_t brand;
    memset(&brand, 0, sizeof brand);
    brand.brand = BRAND;
    memcpy(brand.name, "Invented Hall", 13);
    return cfx_send(CAL_PUT_BRAND, &brand, sizeof brand) == 1;
}

static bool position_ready(const char *name) {
    shifts_position_t position;
    size_t len = strlen(name);
    memset(&position, 0, sizeof position);
    position.pay_cents = 5000;
    memcpy(position.name, name, len < sizeof position.name ? len : sizeof position.name);
    return cfx_send(SHIFTS_PUT_POSITION, &position, sizeof position) == 1;
}

static bool people_ready(void) {
    return cfx_person("Ana Sample", "ana@example.test") == CFX_ANA &&
           cfx_person("Ben Sample", "ben@example.test") == CFX_BEN &&
           cfx_person("Cai Sample", "cai@example.test") == CFX_CAI &&
           cfx_person("Dia Sample", "dia@example.test") == CFX_DIA &&
           cfx_person("Eva Sample", "eva@example.test") == CFX_EVA;
}

bool cfx_open(void) {
    memset(&g_log, 0, sizeof g_log);
    memset(&g_fiscal, 0, sizeof g_fiscal);
    g_log.facts = g_facts;
    g_log.facts_cap = LOG_CAP;
    g_log.signals = g_signals;
    g_log.signals_cap = SIGNALS_CAP;
    if (open_hub(&g_hub, g_memory) != HUB_OK) return false;
    return brand_ready() && position_ready("Bar") && position_ready("Door") && position_ready("Booth") &&
           people_ready();
}

bool cfx_reopen_for_replay(void) {
    return open_hub(&g_replay, g_replay_memory) == HUB_OK && hub_memlog_replay(&g_replay, &g_log) == HUB_OK;
}

const hub_t *cfx_hub(void) {
    return &g_hub;
}

const hub_t *cfx_replayed(void) {
    return &g_replay;
}

const contracts_slice_t *cfx_contracts(void) {
    return hub_slice(&g_hub, CONTRACTS_SLICE);
}

const shifts_slice_t *cfx_shifts(void) {
    return hub_slice(&g_hub, SHIFTS_SLICE);
}

const cal_slice_t *cfx_cal(void) {
    return hub_slice(&g_hub, CLUB_SLICE_CALENDAR);
}

const people_slice_t *cfx_people(void) {
    return hub_slice(&g_hub, CLUB_SLICE_PEOPLE);
}

const sales_slice_t *cfx_sales(void) {
    return hub_slice(&g_hub, SALES_SLICE);
}

const notify_slice_t *cfx_notify(void) {
    return hub_slice(&g_hub, NOTIFY_SLICE);
}

const fiscal_slice_t *cfx_fiscal(void) {
    return &g_fiscal;
}

contracts_rejected_t cfx_rejected(const ev_t *event) {
    contracts_rejected_t rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (event == NULL || !ev_get(event, any_row(CONTRACTS_REJECTED), &rejected, sizeof rejected)) {
        rejected.reason = 0xFF;
    }
    return rejected;
}

unsigned cfx_react_only(uint16_t type, const void *payload, size_t bytes, ev_t *out, unsigned cap) {
    ev_t command = cfx_ev(type, payload, bytes);
    const void *slices[3];
    rx_emit_t emit;
    slices[0] = cfx_contracts();
    slices[1] = cfx_shifts();
    slices[2] = cfx_people();
    emit.ev = out;
    emit.n = 0;
    emit.cap = (uint8_t)cap;
    contracts_react(slices, &command, &emit);
    return emit.n;
}

uint8_t cfx_outcome(uint16_t type, const void *payload, size_t bytes, uint16_t accepted) {
    ev_t out[2];
    unsigned emitted = cfx_react_only(type, payload, bytes, out, 2);
    if (emitted == 0) return CFX_NOTHING;
    if (emitted != 1) return CFX_ODD;
    if (cfx_send(type, payload, bytes) != 1) return CFX_ODD;
    if (out[0].h.type == accepted) return CFX_ACCEPTED;
    if (out[0].h.type == CONTRACTS_REJECTED) return cfx_rejected(&out[0]).reason;
    return CFX_ODD;
}

void cfx_fold(contracts_slice_t *slice, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact = cfx_ev(type, payload, bytes);
    contracts_fold(slice, &fact);
}

int32_t cfx_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int32_t cfx_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int64_t cfx_at(const char *day, int hour, int minute) {
    return eutime_local_to_utc(cfx_day(day), hour * CFX_HOUR + minute * 60, CLUB_UTC_OFFSET_S);
}

uint32_t cfx_person(const char *name, const char *email) {
    ev_t command;
    people_text_t added;
    size_t first = g_log.n_facts;
    if (!people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name))) return 0;
    if (run(&command) == 0 || g_facts[first].h.type != PEOPLE_ADDED) return 0;
    if (!ev_get(&g_facts[first], people_type(PEOPLE_ADDED), &added, sizeof added)) return 0;
    return added.person;
}

static void event_id(uint8_t bytes[CLUB_ID_BYTES], unsigned event) {
    memset(bytes, 0, CLUB_ID_BYTES);
    bytes[0] = EVENT_MARK;
    bytes[1] = (uint8_t)event;
    bytes[2] = (uint8_t)(event >> 8);
    bytes[15] = (uint8_t)event;
}

static bool calendar_event(unsigned event, int64_t start_utc, int64_t end_utc) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    event_id(core.id, event);
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.brand = BRAND;
    core.status = 1;
    core.kind = 1;
    return cfx_send(CAL_PUT_EVENT, &core, sizeof core) == 1 && cfx_last()->h.type != CAL_REJECTED;
}

bool cfx_shift_at(unsigned event, int64_t start_utc, int64_t end_utc, uint8_t position, uint32_t person, bool fixed) {
    shifts_put_t put;
    uint8_t known[CLUB_ID_BYTES];
    event_id(known, event);
    if (cal_event(cfx_cal(), known) == NULL && !calendar_event(event, start_utc, end_utc)) return false;
    memset(&put, 0, sizeof put);
    event_id(put.event, event);
    put.position = position;
    put.person = person;
    put.fix = fixed ? SHIFTS_FIX_TIMES : 0;
    return cfx_send(SHIFTS_ADD, &put, sizeof put) == 1 && cfx_last()->h.type == SHIFTS_ROW_SET;
}

bool cfx_shift(const cfx_shift_t *shift) {
    int64_t start_utc = cfx_at(shift->night, shift->start_hour, shift->start_minute);
    return cfx_shift_at(shift->event, start_utc, start_utc + (int64_t)shift->minutes * 60, shift->position,
                        shift->person, shift->fixed);
}

bool cfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 1000};
    ev_t command = cfx_ev(CLUB_TICK, &tick, sizeof tick);
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    return hub_run(&g_hub, &command, &out, &ran) == HUB_OK;
}

static void text_into(char *field, size_t capacity, uint8_t *length, const char *text) {
    size_t size = strlen(text);
    if (size > capacity) size = capacity;
    memset(field, 0, capacity);
    memcpy(field, text, size);
    *length = (uint8_t)size;
}

bool cfx_unmirrored_device(uint8_t reg, int32_t from_day) {
    fiscal_device_t device;
    ev_t fact;
    memset(&device, 0, sizeof device);
    device.device = (uint8_t)(g_fiscal.n_devices + 1u);
    device.register_kind = reg;
    device.mirror = FISCAL_MIRROR_NONE;
    device.vendor = FISCAL_VENDOR_DATECS;
    device.from_day = from_day;
    text_into(device.label, sizeof device.label, &device.label_len, "journal-1");
    text_into(device.serial, sizeof device.serial, &device.serial_len, "XJ00000101");
    text_into(device.memory, sizeof device.memory, &device.memory_len, "50000101");
    fact = cfx_ev(FISCAL_DEVICE_SET, &device, sizeof device);
    fiscal_fold(&g_fiscal, &fact);
    return fiscal_device(cfx_fiscal(), device.device) != NULL;
}
