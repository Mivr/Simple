#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/pos/changes/tests/changes_fuzz.h"

static const uint32_t ids[] = {0, 1, 2, 3, 4, 5, 6, 7, 9, 12, 17, 22, 30, 41, 99, 0x7FFFFFFFu, 0x80000000u, 0x80000001u,
                               0x80000002u, 0xFFFFFFFEu, 0xFFFFFFFFu};

static const char *const names[] = {"Gin tonic", "gin TONIC", "Espresso", "Лимонада", "ЛИМОНАДА", "Мохито", "Боза", "Ядки",
                                    "Специални", "Hot drinks", "HOT DRINKS", "", " lead", "trail ", "tab\tx", "\xC1\x81x", "\xFF"};

enum { VALID_NAMES = 11, ALL_NAMES = 17 };

void changes_fuzz_require(bool holds) {
    if (!holds) abort();
}

uint32_t changes_fuzz_id(uint8_t selector) {
    return ids[selector % (sizeof ids / sizeof ids[0])];
}

uint32_t changes_fuzz_word(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

void fuzz_name(char *field, size_t bytes, uint8_t selector, bool valid_only) {
    const char *text = names[selector % (valid_only ? VALID_NAMES : ALL_NAMES)];
    memset(field, 0, bytes);
    memcpy(field, text, strlen(text));
}

static uint32_t small(uint8_t selector) {
    return selector % 8u == 7u ? changes_fuzz_id(selector) : 1u + selector % 6u;
}

static void put(unsigned char *payload, const void *value, size_t bytes) {
    memcpy(payload, value, bytes);
}

static void stored_item(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_item_set set = {.key = small(record[2]), .pos_id = small(record[3]), .price_cents = (int32_t)changes_fuzz_word(record + 4),
                        .tax_group = record[8] % 4u, .unit = record[9] % 3u, .n_groups = (uint8_t)(record[10] % 5u),
                        .status = record[11] % 2u, .forbid = record[12] % 2u, .flags = (uint8_t)(record[13] & 0x86u)};
    for (unsigned index = 0; index < set.n_groups; index++) set.groups[index] = changes_fuzz_id((uint8_t)(record[14] + index));
    (void)snprintf(set.inv, sizeof set.inv, "BAR-%u", (unsigned)set.pos_id);
    input->kind = POS_ITEM_SET;
    input->bytes = sizeof set;
    put(payload, &set, sizeof set);
}

static void stored_change(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_change_set set = {.change = small(record[2]), .rev = record[15] % 4u == 0 ? UINT32_MAX : small(record[3]), .key = small(record[4]),
                          .price_cents = (int32_t)changes_fuzz_word(record + 5), .group = changes_fuzz_id(record[9]), .tax_group = record[10] % 4u,
                          .unit = record[11] % 3u, .kind = (uint8_t)(1u + record[12] % 2u), .mask = (uint8_t)(record[13] & 15u),
                          .forbid = record[14] % 2u};
    input->kind = POS_CHANGE_SET;
    input->bytes = sizeof set;
    put(payload, &set, sizeof set);
}

static void stored_category(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_category_change_set set = {.change = small(record[2]), .rev = record[15] % 4u == 0 ? UINT32_MAX : small(record[3]),
                                   .group = POS_GROUP_LOCAL + small(record[4]),
                                   .order = record[5], .kind = (uint8_t)(1u + record[6] % 2u), .mask = (uint8_t)(1u + record[7] % 3u)};
    if (record[8] % 4u == 0) set.group = changes_fuzz_id(record[9]);
    fuzz_name(set.name, sizeof set.name, record[10], true);
    input->kind = POS_CATEGORY_CHANGE_SET;
    input->bytes = sizeof set;
    put(payload, &set, sizeof set);
}

static void stored_small(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_failure failed = {.change = small(record[2]), .rev = small(record[3])};
    pos_change_applied applied = {.change = small(record[2]), .rev = small(record[3]), .key = small(record[4]),
                                  .pos_id = small(record[5]), .outcome = (uint8_t)(1u + record[6] % 2u)};
    pos_category_applied done = {.change = small(record[2]), .rev = small(record[3]), .group = POS_GROUP_LOCAL + small(record[4]),
                                 .pos_group = changes_fuzz_id(record[5]), .outcome = (uint8_t)(1u + record[6] % 2u)};
    fuzz_name(failed.reason, sizeof failed.reason, record[7], true);
    input->kind = (uint16_t[]){POS_CHANGE_FAILED, POS_CHANGE_APPLIED, POS_CATEGORY_APPLIED, POS_CATEGORY_FAILED}[record[1] % 4u];
    input->bytes = input->kind == POS_CHANGE_APPLIED ? sizeof applied : input->kind == POS_CATEGORY_APPLIED ? sizeof done : sizeof failed;
    if (input->kind == POS_CHANGE_APPLIED) put(payload, &applied, sizeof applied);
    else if (input->kind == POS_CATEGORY_APPLIED) put(payload, &done, sizeof done);
    else put(payload, &failed, sizeof failed);
}

static void stored_ids(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_group_id fact = {.group = changes_fuzz_id(record[2])};
    pos_group named = {.group = changes_fuzz_id(record[2]), .flags = record[3] % 2u};
    pos_category_set listed = {.group = changes_fuzz_id(record[2]), .order = (int32_t)(record[3] % 12u), .flags = (uint8_t)(record[4] & 12u)};
    fuzz_name(named.name, sizeof named.name, record[5], true);
    input->kind = (uint16_t[]){POS_CATEGORY_GONE, POS_CATEGORY_DROPPED, POS_GROUP_DROPPED, POS_GROUP_SET, POS_CATEGORY_SET,
                               POS_ITEM_GONE}[record[1] % 6u];
    input->bytes = input->kind == POS_GROUP_SET ? sizeof named : input->kind == POS_CATEGORY_SET ? sizeof listed : sizeof fact;
    if (input->kind == POS_GROUP_SET) put(payload, &named, sizeof named);
    else if (input->kind == POS_CATEGORY_SET) put(payload, &listed, sizeof listed);
    else put(payload, &fact, sizeof fact);
}

bool changes_fuzz_stored(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    memset(payload, 0, FUZZ_PAYLOAD_BYTES);
    switch (record[0] % 6u) {
    case 0: stored_item(record, payload, input); break;
    case 1: stored_change(record, payload, input); break;
    case 2: stored_category(record, payload, input); break;
    case 3: stored_small(record, payload, input); break;
    default: stored_ids(record, payload, input); break;
    }
    return true;
}
