#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

enum { FACTS_CAP = 16, BRAND = 1, EVENT_MARK = 0xE7, RECEIPT_BASE = 5000, SPREAD = 50, FILLER_NAME = 32 };

static ev_t g_facts[FACTS_CAP];
static uint32_t g_next_receipt = RECEIPT_BASE;
static unsigned g_fillers;

static bool send(uint16_t type, const void *payload, size_t bytes, uint16_t expected) {
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, ltfx_type(type), payload, bytes)) return false;
    if (!ltfx_send_real(&command, g_facts, FACTS_CAP, &n_facts)) return false;
    return n_facts > 0 && g_facts[0].h.type == expected;
}

static bool position_ready(const char *name) {
    shifts_position_t position;
    memset(&position, 0, sizeof position);
    position.pay_cents = 5000;
    memcpy(position.name, name, strlen(name));
    return send(SHIFTS_PUT_POSITION, &position, sizeof position, SHIFTS_POSITION_SET);
}

bool ltfx_ready(void) {
    cal_brand_t brand;
    memset(&brand, 0, sizeof brand);
    brand.brand = BRAND;
    memcpy(brand.name, "Invented Hall", 13);
    return send(CAL_PUT_BRAND, &brand, sizeof brand, CAL_BRAND_SET) && position_ready("Bar") &&
           position_ready("Door") && position_ready("Booth");
}

uint32_t ltfx_person(const char *name, const char *email) {
    ev_t command;
    people_text_t added;
    size_t n_facts = 0;
    if (!people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name))) return 0;
    if (!ltfx_send_real(&command, g_facts, FACTS_CAP, &n_facts) || n_facts == 0) return 0;
    if (g_facts[0].h.type != PEOPLE_ADDED) return 0;
    if (!ev_get(&g_facts[0], people_type(PEOPLE_ADDED), &added, sizeof added)) return 0;
    return added.person;
}

uint32_t ltfx_fillers(unsigned count) {
    char name[FILLER_NAME], email[FILLER_NAME];
    unsigned index;
    uint32_t last = 0;
    for (index = 0; index < count; index++) {
        unsigned number = g_fillers++;
        memcpy(name, "Filler AA", 10);
        memcpy(email, "filler-aa@example.test", 23);
        name[7] = (char)('A' + number / 26u % 26u);
        name[8] = (char)('A' + number % 26u);
        email[7] = (char)('a' + number / 26u % 26u);
        email[8] = (char)('a' + number % 26u);
        last = ltfx_person(name, email);
        if (last == 0) return 0;
    }
    return last;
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
    return send(CAL_PUT_EVENT, &core, sizeof core, CAL_EVENT_SET);
}

bool ltfx_shift(const ltfx_shift_t *shift) {
    int64_t start_utc = ltfx_local(shift->night, shift->hour, shift->minute);
    shifts_put_t put;
    memset(&put, 0, sizeof put);
    event_id(put.event, shift->event);
    if (!calendar_event(shift->event, start_utc, start_utc + (int64_t)shift->minutes * 60)) return false;
    put.position = shift->position;
    put.person = shift->person;
    put.fix = shift->fixed ? SHIFTS_FIX_TIMES : 0;
    return send(SHIFTS_ADD, &put, sizeof put, SHIFTS_ROW_SET);
}

bool ltfx_receipts(int32_t night, uint8_t reg, int hour, unsigned count, int32_t cents_each) {
    sales_receipt_t receipt;
    unsigned index;
    for (index = 0; index < count; index++) {
        memset(&receipt, 0, sizeof receipt);
        receipt.receipt = g_next_receipt++;
        receipt.night = night;
        receipt.complete_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + (int64_t)hour * 3600 +
                               (int64_t)(index % SPREAD) * 60;
        receipt.cash_cents = cents_each;
        receipt.reg = reg;
        receipt.status = SALES_STATUS_COMPLETE;
        receipt.kind = SALES_KIND_SALE;
        if (!send(SALES_PUT_RECEIPT, &receipt, sizeof receipt, SALES_RECEIPT_SET)) return false;
    }
    return true;
}

static const ev_type_t *fiscal_row(uint16_t type) {
    size_t row;
    for (row = 0; row < fiscal_n_types; row++) {
        if (fiscal_types[row].id == type) return &fiscal_types[row];
    }
    return NULL;
}

static void text_into(char *field, size_t capacity, uint8_t *length, const char *text) {
    size_t size = strlen(text);
    if (size > capacity) size = capacity;
    memset(field, 0, capacity);
    memcpy(field, text, size);
    *length = (uint8_t)size;
}

bool ltfx_unmirrored_device(uint8_t reg, int32_t from_day) {
    fiscal_slice_t *fiscal = ltfx_fiscal();
    fiscal_device_t device;
    ev_t fact;
    memset(&device, 0, sizeof device);
    device.device = (uint8_t)(fiscal->n_devices + 1u);
    device.register_kind = reg;
    device.mirror = FISCAL_MIRROR_NONE;
    device.vendor = FISCAL_VENDOR_DATECS;
    device.from_day = from_day;
    text_into(device.label, sizeof device.label, &device.label_len, "journal-1");
    text_into(device.serial, sizeof device.serial, &device.serial_len, "XJ00000101");
    text_into(device.memory, sizeof device.memory, &device.memory_len, "50000101");
    memset(&fact, 0, sizeof fact);
    if (!ev_put(&fact, fiscal_row(FISCAL_DEVICE_SET), &device, sizeof device)) return false;
    fiscal_fold(fiscal, &fact);
    return fiscal_device(fiscal, device.device) != NULL;
}

contracts_contract_t ltfx_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes) {
    contracts_contract_t contract;
    memset(&contract, 0, sizeof contract);
    contract.kind = kind;
    contract.person = person;
    contract.start_day = ltfx_day(start_day);
    contract.daily_minutes = daily_minutes;
    if (kind == CONTRACTS_PART_TIME || kind == CONTRACTS_FULL_TIME) {
        contract.register_day = contract.start_day;
        contract.medical_day = contract.start_day;
        contract.break_minutes = 30;
    }
    return contract;
}

bool ltfx_put(const contracts_contract_t *contract) {
    return send(CONTRACTS_PUT, contract, sizeof *contract, CONTRACTS_CONTRACT_SET);
}
