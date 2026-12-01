#ifndef MONTHEND_TESTS_MEFX_H
#define MONTHEND_TESTS_MEFX_H

#include "systems/club/books/monthend/monthend.h"

enum {
    MEFX_PERSON = 41,
    MEFX_OTHER_PERSON = 42,
    MEFX_DAY_S = 86400,
    MEFX_NOON_S = 43200,
    MEFX_LAST_SECOND = 86399,
    MEFX_DECIDED_ON = 10,
    MEFX_FACTS_CAP = 1
};

enum { MEFX_NOTHING = 100, MEFX_ACCEPTED = 101, MEFX_ODD = 102 };

extern const char mefx_eik_short[];
extern const char mefx_eik_long[];
extern const char mefx_eik_other[];

ev_t mefx_ev(uint16_t type, const void *payload, size_t bytes);
bool mefx_is(core_str_t text, const char *expected);
int32_t mefx_month(const char *text);
int32_t mefx_day_of(int32_t month_first, int32_t day_of_month);
int64_t mefx_local_utc(int32_t day, int32_t second_of_day);
int64_t mefx_decided_after(int32_t month_first);

monthend_mark_t mefx_mark(int32_t month_first, uint8_t item, uint8_t action, const char *note);
monthend_mark_t mefx_waiver(int32_t month_first, uint8_t item, uint8_t subject, uint8_t report, const char *note);
monthend_close_t mefx_close(int32_t month_first);
monthend_reopen_t mefx_reopen(int32_t month_first, const char *note);
monthend_class_t mefx_class(const char *eik, uint8_t class_kind);
void mefx_eik_of(uint32_t seed, char eik[MONTHEND_EIK_BYTES]);

unsigned mefx_react(const monthend_slice_t *slice, const ev_t *command, ev_t *out);
unsigned mefx_deliver(monthend_slice_t *slice, const ev_t *command, ev_t *out);
unsigned mefx_run(monthend_slice_t *slice, uint16_t type, const void *payload, size_t bytes, ev_t *out);

monthend_rejected_t mefx_rejected(const ev_t *event);
bool mefx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason);
bool mefx_emitted(unsigned emitted, const ev_t *out, uint16_t type);

uint8_t mefx_mark_outcome(monthend_slice_t *slice, const monthend_mark_t *mark);
uint8_t mefx_close_outcome(monthend_slice_t *slice, const monthend_close_t *closing);
uint8_t mefx_reopen_outcome(monthend_slice_t *slice, const monthend_reopen_t *reopen);
uint8_t mefx_class_outcome(monthend_slice_t *slice, const monthend_class_t *entry);
bool mefx_close_month(monthend_slice_t *slice, int32_t month_first);
#endif
