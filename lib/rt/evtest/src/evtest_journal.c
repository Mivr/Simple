#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtest/src/evtest_kit_internal.h"

uint64_t evtest_journal_need(uint32_t len) {
    return EVTEST_JOURNAL_HEAD_BYTES + (((uint64_t)len + EV_ALIGN - 1u) & ~(uint64_t)(EV_ALIGN - 1u));
}

uint32_t evtest_journal_room(const evtest_kit *kit) {
    if (kit->extra.journal == NULL || kit->journal_used > kit->extra.journal_bytes) return 0;
    return kit->extra.journal_bytes - kit->journal_used;
}

bool evtest_journal_add(evtest_kit *kit, const evtest_journal_head *head, const void *payload) {
    uint64_t need = evtest_journal_need(head->len);
    unsigned char *place;
    if (need > evtest_journal_room(kit) || (payload == NULL && head->len > 0)) return false;
    place = kit->extra.journal + kit->journal_used;
    memset(place, 0, (size_t)need);
    memcpy(place, head, sizeof *head);
    if (head->len > 0) memcpy(place + EVTEST_JOURNAL_HEAD_BYTES, payload, head->len);
    kit->journal_used += (uint32_t)need;
    return true;
}

static uint32_t entry_cap(uint16_t kind) {
    return kind == EVTEST_PRESET_KIND ? (uint32_t)EV_MAX_STATE_BYTES : (uint32_t)EV_MAX_PAYLOAD_BYTES;
}

bool evtest_journal_entry_at(const evtest_kit *kit, uint32_t offset, evtest_journal_entry *entry) {
    uint32_t left;
    if (offset >= kit->journal_used || kit->journal_used > kit->extra.journal_bytes) return false;
    left = kit->journal_used - offset;
    if (left < EVTEST_JOURNAL_HEAD_BYTES) return false;
    memcpy(&entry->head, kit->extra.journal + offset, sizeof entry->head);
    if (entry->head.len > entry_cap(entry->head.kind) || evtest_journal_need(entry->head.len) > left) return false;
    entry->size = (uint32_t)evtest_journal_need(entry->head.len);
    entry->payload = kit->extra.journal + offset + EVTEST_JOURNAL_HEAD_BYTES;
    return true;
}

bool evtest_journal_has_seq(const evtest_kit *kit, uint64_t seq) {
    evtest_journal_entry entry;
    uint32_t offset = 0;
    if (kit->extra.journal == NULL) return false;
    while (evtest_journal_entry_at(kit, offset, &entry)) {
        if (entry.head.kind != EVTEST_PRESET_KIND && entry.head.seq == seq) return true;
        offset += entry.size;
    }
    return false;
}

static bool head_clean(const evtest_journal_head *head) {
    for (uint32_t index = 0; index < sizeof head->reserved; index++) {
        if (head->reserved[index] != 0) return false;
    }
    return head->stored <= 1u;
}

static bool preset_holds(const evtest_kit *kit, const evtest_journal_entry *entry) {
    uint32_t bytes = 0;
    const evtest_journal_head *head = &entry->head;
    if (head->seq != 0 || head->cause != 0 || head->time_us != 0 || head->stored != 0) return false;
    return evtest_selector_place(&kit->bench, head->selector, &bytes) != NULL && bytes == head->len;
}

static bool event_holds(const evtest_kit *kit, const evtest_journal_entry *entry) {
    const ev_entry *declared = evtest_entry_of(&kit->bench, entry->head.kind);
    if (entry->head.selector != 0 || declared == NULL) return false;
    return evcat_layout(declared, entry->payload, entry->head.len) == EVCAT_VALID;
}

static bool entry_holds(const evtest_kit *kit, const evtest_journal_entry *entry) {
    if (!head_clean(&entry->head)) return false;
    return entry->head.kind == EVTEST_PRESET_KIND ? preset_holds(kit, entry) : event_holds(kit, entry);
}

static bool journal_holds(const evtest_kit *kit) {
    evtest_journal_entry entry;
    uint32_t offset = 0;
    if (kit->extra.journal == NULL || kit->journal_used > kit->extra.journal_bytes) return false;
    while (offset < kit->journal_used) {
        if (!evtest_journal_entry_at(kit, offset, &entry) || !entry_holds(kit, &entry)) return false;
        offset += entry.size;
    }
    return true;
}

static void apply(evtest_kit *kit, const evtest_journal_entry *entry) {
    const evtest_journal_head *head = &entry->head;
    ev_head record = {.len = head->len, .kind = head->kind, .reserved = 0, .seq = head->seq, .cause = head->cause,
                      .time_us = head->time_us};
    uint32_t bytes = 0;
    unsigned char *place;
    if (head->kind != EVTEST_PRESET_KIND) {
        evstep_fold(&kit->bench.plan, EVTEST_SYSTEM, &record, entry->payload);
        return;
    }
    place = evtest_selector_place(&kit->bench, head->selector, &bytes);
    if (place != NULL && bytes == head->len && bytes > 0) memcpy(place, entry->payload, bytes);
}

static void keep_system_number(evtest *bench) {
    uint16_t count = evplan_instance_count(&bench->plan, EVTEST_SYSTEM);
    uint16_t number = bench->config.system_number == 0 ? 1 : bench->config.system_number;
    for (uint16_t index = 0; index < count; index++) {
        evplan_instance *found = evplan_instance_at(&bench->plan, EVTEST_SYSTEM, index);
        if (found != NULL) found->view.system = number;
    }
}

bool evtest_journal_refold(evtest_kit *kit) {
    evtest_journal_entry entry;
    uint32_t offset = 0;
    if (!journal_holds(kit)) return false;
    evplan_clear_states(&kit->bench.plan, EVTEST_SYSTEM);
    keep_system_number(&kit->bench);
    while (evtest_journal_entry_at(kit, offset, &entry)) {
        apply(kit, &entry);
        offset += entry.size;
    }
    return true;
}

evtest_journal_head evtest_record_entry(const ev_head *head, bool stored) {
    evtest_journal_head entry;
    memset(&entry, 0, sizeof entry);
    entry.kind = head->kind;
    entry.len = head->len;
    entry.time_us = head->time_us;
    entry.stored = stored ? 1u : 0u;
    entry.seq = head->seq;
    entry.cause = head->cause;
    return entry;
}

bool evtest_kit_take(evtest_kit *kit, const ev_head *head, const unsigned char *payload, bool stored) {
    evtest_journal_head entry = evtest_record_entry(head, stored);
    if (!evtest_journal_add(kit, &entry, payload)) return false;
    evstep_fold(&kit->bench.plan, EVTEST_SYSTEM, head, payload);
    return true;
}
