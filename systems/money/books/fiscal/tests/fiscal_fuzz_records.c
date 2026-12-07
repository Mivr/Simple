#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/tests/fiscal_fuzz.h"

enum { MONTH_TEXTS = 6, DAY_TEXTS = 5, CLEAN_TEXTS = 4, MIX_SHIFT = 31, DEVICE_SPOILS = 14, REPORT_SPOILS = 12 };

static const uint64_t mix_add = 0x9E3779B97F4A7C15u;
static const uint64_t mix_first = 0xBF58476D1CE4E5B9u;
static const uint64_t mix_second = 0x94D049BB133111EBu;

static const char *const month_texts[MONTH_TEXTS] = {"2026-11", "2026-10", "2026-12", "2026-06", "2000-01", "2099-12"};
static const char *const day_texts[DAY_TEXTS] = {"2026-01-01", "2026-06-01", "2026-10-01", "2026-11-15", "2026-12-31"};
static const char *const serials[CLEAN_TEXTS] = {"XB000101", "XB000102", "XD000201", "XJ000301"};
static const char *const memories[CLEAN_TEXTS] = {"50000101", "", "50000102", "9"};
static const char *const labels[CLEAN_TEXTS] = {"bar-1", "door-1", "bar-main", "j"};
static const char *const odd_labels[2] = {"Bar", "1b"};
static const int64_t amounts[] = {0, 120000, -45000, 10000000000, -10000000000};
static const int64_t past_limit[] = {10000000001, -10000000001, INT64_MAX, INT64_MIN};

fuzz_draw fuzz_start(const uint8_t *seed) {
    uint64_t low = 0;
    uint64_t high = 0;
    fuzz_draw draw;
    memcpy(&low, seed, sizeof low);
    memcpy(&high, seed + sizeof low, sizeof high);
    draw.state = low ^ (high * mix_first);
    return draw;
}

uint32_t fiscal_fuzz_pick(fuzz_draw *draw, uint32_t count) {
    uint64_t value;
    draw->state += mix_add;
    value = draw->state;
    value = (value ^ (value >> 30)) * mix_first;
    value = (value ^ (value >> 27)) * mix_second;
    value ^= value >> MIX_SHIFT;
    return count == 0 ? 0 : (uint32_t)(value % count);
}

int32_t fiscal_fuzz_month(fuzz_draw *draw) {
    uint32_t choice = fiscal_fuzz_pick(draw, 16);
    if (choice < 9) return bench_month(month_texts[choice % 3u]);
    return bench_month(month_texts[choice % MONTH_TEXTS]);
}

static int32_t odd_month(fuzz_draw *draw) {
    static const int32_t odd[] = {BOOKS_DAY_MIN - 31, BOOKS_DAY_MAX + 1, 0, -1, INT32_MIN, INT32_MAX};
    if (fiscal_fuzz_pick(draw, 2) == 0) return fiscal_fuzz_month(draw) + 1 + (int32_t)fiscal_fuzz_pick(draw, 27);
    return odd[fiscal_fuzz_pick(draw, sizeof odd / sizeof odd[0])];
}

int32_t fiscal_fuzz_day(fuzz_draw *draw) {
    return fiscal_bench_day(day_texts[fiscal_fuzz_pick(draw, DAY_TEXTS)]);
}

int64_t fuzz_amount(fuzz_draw *draw) {
    uint32_t choice = fiscal_fuzz_pick(draw, 16);
    if (choice == 0) return (int64_t)fiscal_fuzz_pick(draw, 1000000) - 500000;
    if (choice == 1) return past_limit[fiscal_fuzz_pick(draw, sizeof past_limit / sizeof past_limit[0])];
    return amounts[fiscal_fuzz_pick(draw, sizeof amounts / sizeof amounts[0])];
}

static void clean_device(fuzz_draw *draw, books_fiscal_device_set *device) {
    int32_t until = fiscal_fuzz_day(draw);
    device->mirror = (uint8_t)(1u + fiscal_fuzz_pick(draw, 2));
    device->register_kind = (uint8_t)(1u + fiscal_fuzz_pick(draw, device->mirror == BOOKS_MIRROR_POS ? 2u : 3u));
    device->vendor = (uint8_t)(1u + fiscal_fuzz_pick(draw, 3));
    device->pos_register = device->mirror == BOOKS_MIRROR_POS ? BENCH_POS_REGISTER : 0;
    device->from_day = fiscal_fuzz_pick(draw, 8) == 0 ? BOOKS_DAY_MIN : fiscal_fuzz_day(draw);
    device->to_day = fiscal_fuzz_pick(draw, 2) == 0 || until < device->from_day ? 0 : until;
    fiscal_bench_text(device->serial, BOOKS_SERIAL_MAX, &device->serial_len, serials[fiscal_fuzz_pick(draw, CLEAN_TEXTS)]);
    fiscal_bench_text(device->memory, BOOKS_MEMORY_MAX, &device->memory_len, memories[fiscal_fuzz_pick(draw, CLEAN_TEXTS)]);
    fiscal_bench_text(device->label, BOOKS_DEVICE_LABEL_MAX, &device->label_len, labels[fiscal_fuzz_pick(draw, CLEAN_TEXTS)]);
}

static void spoil_texts(fuzz_draw *draw, books_fiscal_device_set *device, uint32_t spoil) {
    switch (spoil) {
    case 5: fiscal_bench_text(device->serial, BOOKS_SERIAL_MAX, &device->serial_len, "xb01"); break;
    case 6: fiscal_bench_text(device->serial, BOOKS_SERIAL_MAX, &device->serial_len, ""); break;
    case 7: device->serial[device->serial_len + 1u] = 'Q'; break;
    case 8: fiscal_bench_text(device->label, BOOKS_DEVICE_LABEL_MAX, &device->label_len, odd_labels[fiscal_fuzz_pick(draw, 2)]); break;
    case 9: fiscal_bench_text(device->memory, BOOKS_MEMORY_MAX, &device->memory_len, "5000-0"); break;
    case 10: device->label_len = (uint8_t)(fiscal_fuzz_pick(draw, 2) == 0 ? UINT8_MAX : BOOKS_DEVICE_LABEL_MAX + 1); break;
    default: device->reserved[fiscal_fuzz_pick(draw, sizeof device->reserved)] = 1; break;
    }
}

static void spoil_device(fuzz_draw *draw, books_fiscal_device_set *device) {
    uint32_t spoil = fiscal_fuzz_pick(draw, DEVICE_SPOILS);
    switch (spoil) {
    case 0: device->register_kind = (uint8_t)(fiscal_fuzz_pick(draw, 2) * 4u); break;
    case 1: device->vendor = (uint8_t)(fiscal_fuzz_pick(draw, 2) * 4u); break;
    case 2: device->mirror = (uint8_t)(fiscal_fuzz_pick(draw, 2) * 3u); break;
    case 3: device->pos_register ^= BENCH_POS_REGISTER; break;
    case 4: device->register_kind = BOOKS_REGISTER_OTHER; break;
    case 11: device->from_day = BOOKS_DAY_MIN - 1 + (int32_t)fiscal_fuzz_pick(draw, 2) * (BOOKS_DAY_MAX - BOOKS_DAY_MIN + 2); break;
    case 12: device->to_day = fiscal_fuzz_pick(draw, 2) == 0 ? device->from_day - 1 : BOOKS_DAY_MAX + 1; break;
    default: spoil_texts(draw, device, spoil); break;
    }
}

void fuzz_device_fields(fuzz_draw *draw, books_fiscal_device_set *device) {
    clean_device(draw, device);
    if (fiscal_fuzz_pick(draw, 4) == 0) spoil_device(draw, device);
}

static void clean_figures(fuzz_draw *draw, books_fiscal_report_set *report) {
    static const uint32_t firsts[] = {0, 191, 1, UINT32_MAX - 29};
    static const uint32_t lasts[] = {0, 220, 30, UINT32_MAX};
    uint32_t span = fiscal_fuzz_pick(draw, 4);
    for (uint32_t index = 0; index < BOOKS_AMOUNTS; index++) report->amounts[index] = fuzz_amount(draw);
    if (report->kind == BOOKS_REPORT_VAT) {
        report->rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
        report->rates[FISCAL_GROUP_V] = fiscal_fuzz_pick(draw, 4) == 0 ? 0 : FISCAL_RATE_STANDARD;
        report->rates[FISCAL_GROUP_G] = fiscal_fuzz_pick(draw, 4) == 0 ? BOOKS_RATE_MAX : 900;
    }
    report->first_z = firsts[span];
    report->last_z = lasts[span];
    report->z_count = span == 0 ? 0 : (uint8_t)(span == 1 ? 30 : 30 - fiscal_fuzz_pick(draw, 2));
}

static void clean_report(fuzz_draw *draw, books_fiscal_report_set *report) {
    report->device = (uint8_t)(fiscal_fuzz_pick(draw, 10) == 0 ? 4 : 1 + fiscal_fuzz_pick(draw, 3));
    report->kind = (uint8_t)(1u + fiscal_fuzz_pick(draw, 2));
    report->currency = fiscal_fuzz_pick(draw, 5) == 0 ? BENCH_LEVA : FISCAL_EURO;
    report->month_day = fiscal_fuzz_month(draw);
    report->source = (uint8_t)(1u + fiscal_fuzz_pick(draw, 2));
    report->file = report->source == BOOKS_REPORT_PRINTED && fiscal_fuzz_pick(draw, 2) == 0 ? BENCH_FILE_BASE : 0;
    report->flags = fiscal_fuzz_pick(draw, 4) == 0 ? BOOKS_REPORT_CHECKED : 0;
    if (report->kind == BOOKS_REPORT_VAT && fiscal_fuzz_pick(draw, 8) == 0) report->flags |= BOOKS_REPORT_OTHER_GROUPS;
    report->review = (uint8_t)(fiscal_fuzz_pick(draw, 4) == 0 ? fiscal_fuzz_pick(draw, BOOKS_REVIEW_ALL + 1) : 0);
    clean_figures(draw, report);
}

static void spoil_figures(fuzz_draw *draw, books_fiscal_report_set *report, uint32_t spoil) {
    switch (spoil) {
    case 8: report->rates[fiscal_fuzz_pick(draw, BOOKS_RATES)] = (uint16_t)(fiscal_fuzz_pick(draw, 2) == 0 ? 900 : 2501); break;
    case 9: report->first_z = report->last_z + 1u; break;
    case 10: report->z_count = (uint8_t)(fiscal_fuzz_pick(draw, 2) == 0 ? UINT8_MAX : 0); break;
    default: report->amounts[fiscal_fuzz_pick(draw, BOOKS_AMOUNTS)] = past_limit[fiscal_fuzz_pick(draw, 4)]; break;
    }
}

static void spoil_report(fuzz_draw *draw, books_fiscal_report_set *report) {
    uint32_t spoil = fiscal_fuzz_pick(draw, REPORT_SPOILS);
    switch (spoil) {
    case 0: report->device = (uint8_t)(fiscal_fuzz_pick(draw, 2) * 9u); break;
    case 1: report->kind = (uint8_t)(fiscal_fuzz_pick(draw, 2) * 3u); break;
    case 2: report->currency = (uint16_t)(fiscal_fuzz_pick(draw, 2) * 1000u); break;
    case 3: report->month_day = odd_month(draw); break;
    case 4: report->file = 1500; break;
    case 5: report->flags = (uint8_t)(4u - 2u * fiscal_fuzz_pick(draw, 2)); break;
    case 6: report->review = BOOKS_REVIEW_ALL + 1; break;
    case 7: report->source = (uint8_t)(fiscal_fuzz_pick(draw, 2) * 3u); break;
    default: spoil_figures(draw, report, spoil); break;
    }
}

void fuzz_report_fields(fuzz_draw *draw, books_fiscal_report_set *report) {
    clean_report(draw, report);
    if (fiscal_fuzz_pick(draw, 4) == 0) spoil_report(draw, report);
}
