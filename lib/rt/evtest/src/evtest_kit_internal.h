#ifndef LIB_RT_EVTEST_SRC_EVTEST_KIT_INTERNAL_H
#define LIB_RT_EVTEST_SRC_EVTEST_KIT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "lib/rt/evtest/src/evtest_internal.h"

enum { EVTEST_JOURNAL_HEAD_BYTES = 40, EVTEST_PRESET_KIND = EV_NO_KIND };

typedef struct {
    uint16_t kind;
    uint16_t selector;
    uint32_t len;
    int64_t time_us;
    uint8_t stored;
    uint8_t reserved[7];
    uint64_t seq;
    uint64_t cause;
} evtest_journal_head;

typedef struct {
    evtest_journal_head head;
    const unsigned char *payload;
    uint32_t size;
} evtest_journal_entry;

_Static_assert(sizeof(evtest_journal_head) == EVTEST_JOURNAL_HEAD_BYTES, "a journal entry head is 40 bytes");

bool evtest_kit_usable(const evtest_kit *kit);
evtest_refusal_info evtest_no_refusal(void);
void evtest_kit_note_refusal(evtest_kit *kit, const ev_step_refused *refused);
void evtest_kit_recover(evtest_kit *kit);
uint64_t evtest_journal_need(uint32_t len);
uint32_t evtest_journal_room(const evtest_kit *kit);
bool evtest_journal_add(evtest_kit *kit, const evtest_journal_head *head, const void *payload);
bool evtest_journal_entry_at(const evtest_kit *kit, uint32_t offset, evtest_journal_entry *entry);
bool evtest_journal_has_seq(const evtest_kit *kit, uint64_t seq);
bool evtest_journal_refold(evtest_kit *kit);
unsigned char *evtest_selector_place(const evtest *bench, uint16_t selector, uint32_t *bytes);
evtest_journal_head evtest_record_entry(const ev_head *head, bool stored);
bool evtest_kit_take(evtest_kit *kit, const ev_head *head, const unsigned char *payload, bool stored);
bool evtest_next_record(const unsigned char *bytes, uint32_t end, uint32_t *offset, rawfile_record *record);

#endif
