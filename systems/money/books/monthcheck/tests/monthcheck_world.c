#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { LOG_ENTRIES = 4096, LOG_BYTES = 1048576, COPY_BYTES = 4096, WORLDS = 2, MICROS = 1000000, FIRST_SEQ = 100, WORLD_TARGETS = 8 };

static const int64_t START_S = 1793966400;

typedef struct world_logged {
    uint32_t start;
    uint32_t length;
    uint64_t seq;
    int64_t time_us;
    uint16_t kind;
    uint8_t target;
    uint8_t reserved[5];
} world_logged;

static world_states worlds[WORLDS];
static world_logged entries[LOG_ENTRIES];
static _Alignas(8) unsigned char log_bytes[LOG_BYTES];
static uint32_t entry_count;
static uint32_t bytes_used;
static uint32_t current;
static int64_t fold_time_us = START_S * MICROS;

int32_t world_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int64_t world_utc(const char *day, int32_t second_of_day) {
    return eutime_local_to_utc(world_day(day), second_of_day, MONTHCHECK_UTC_OFFSET_S);
}

void world_use(uint32_t index) {
    current = index < WORLDS ? index : WORLD_FIRST;
}

world_states *world_now(void) {
    return &worlds[current];
}

void world_reset(void) {
    memset(&worlds[current], 0, sizeof worlds[current]);
    worlds[current].next_seq = FIRST_SEQ;
    fold_time_us = START_S * MICROS;
    if (current != WORLD_FIRST) return;
    entry_count = 0;
    bytes_used = 0;
}

void world_time(int64_t time_s) {
    fold_time_us = time_s * MICROS;
}

void world_clock_us(int64_t time_us) {
    fold_time_us = time_us;
}

int64_t world_time_us(void) {
    return fold_time_us;
}

monthcheck_inputs monthcheck_world_inputs(void) {
    world_states *world = world_now();
    monthcheck_inputs inputs = {.bank = &world->bankbook.book, .months = &world->monthend.months,
                                .recon = &world->recon.matches, .fiscal = &world->fiscal.book,
                                .ledger = &world->ledger.ledger, .invoices = &world->invoices.invoices,
                                .sales = &world->sales.sales, .venue = &world->venue.venue};
    return inputs;
}

static const ev_module *module_of(uint8_t target) {
    static const ev_module *const modules[] = {&monthcheck_module, &recon_module, &fiscal_module,
                                               &money_ledger_shared_module, &money_sales_shared_module,
                                               &money_venue_module, &bankbook_module, &monthend_module};
    return target < sizeof modules / sizeof modules[0] ? modules[target] : NULL;
}

static unsigned char *state_of(uint8_t target) {
    world_states *world = world_now();
    unsigned char *states[] = {(unsigned char *)&world->mine, (unsigned char *)&world->recon,
                               (unsigned char *)&world->fiscal, (unsigned char *)&world->ledger,
                               (unsigned char *)&world->sales, (unsigned char *)&world->venue,
                               (unsigned char *)&world->bankbook, (unsigned char *)&world->monthend};
    return target < sizeof states / sizeof states[0] ? states[target] : NULL;
}

static bool fold_into(uint8_t target, const ev_head *head, const unsigned char *payload) {
    const ev_module *module = module_of(target);
    if (module == NULL) return false;
    for (uint16_t index = 0; index < module->selector_count; index++) {
        const ev_selector *selector = &module->selectors[index];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != head->kind || head->len < selector->folds[fold].least) continue;
            selector->folds[fold].fold(state_of(target) + selector->offset, head, payload);
            return true;
        }
    }
    return false;
}

static void log_put(uint8_t target, const ev_head *head, const unsigned char *payload) {
    uint32_t room = (head->len + 7u) & ~7u;
    if (current != WORLD_FIRST || entry_count >= LOG_ENTRIES || LOG_BYTES - bytes_used < room) return;
    memcpy(log_bytes + bytes_used, payload, head->len);
    entries[entry_count] = (world_logged){.start = bytes_used, .length = head->len, .seq = head->seq,
                                          .time_us = head->time_us,
                                          .kind = head->kind, .target = target};
    entry_count++;
    bytes_used += room;
}

bool world_fold(uint8_t target, uint16_t kind, const void *payload, uint32_t length) {
    static _Alignas(8) unsigned char copy[COPY_BYTES];
    ev_head head = {.len = length, .kind = kind, .seq = world_now()->next_seq, .time_us = fold_time_us};
    if (length > sizeof copy) return false;
    memcpy(copy, payload, length);
    world_now()->next_seq++;
    if (!fold_into(target, &head, copy)) return false;
    log_put(target, &head, copy);
    for (uint8_t other = 0; other < WORLD_TARGETS; other++) {
        if (other != target && fold_into(other, &head, copy)) log_put(other, &head, copy);
    }
    return true;
}

void world_replay(void) {
    world_states *first = &worlds[WORLD_FIRST];
    uint32_t kept = current;
    current = WORLD_SECOND;
    world_reset();
    memcpy(&worlds[WORLD_SECOND].invoices, &first->invoices, sizeof first->invoices);
    for (uint32_t index = 0; index < entry_count; index++) {
        ev_head head = {.len = entries[index].length, .kind = entries[index].kind, .seq = entries[index].seq,
                        .time_us = entries[index].time_us};
        (void)fold_into(entries[index].target, &head, log_bytes + entries[index].start);
    }
    worlds[WORLD_SECOND].next_seq = first->next_seq;
    worlds[WORLD_SECOND].opened = first->opened;
    current = kept;
}

bool world_check(const char *month, const char *today, monthcheck_list *list) {
    monthcheck_inputs inputs = monthcheck_world_inputs();
    return monthcheck_check(&inputs, world_day(month), world_day(today), list);
}

bool world_figures(const char *month, books_month_figures *figures) {
    monthcheck_inputs inputs = monthcheck_world_inputs();
    return monthcheck_figures(&inputs, world_day(month), figures);
}
