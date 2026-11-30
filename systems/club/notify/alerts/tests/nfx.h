#ifndef ALERTS_TESTS_NFX_H
#define ALERTS_TESTS_NFX_H

#include "systems/club/notify/alerts/alerts.h"

enum {
    NFX_NOW = 1796000000,
    NFX_NIGHT = 20787,
    NFX_PERSON = 7,
    NFX_ACCEPTED = 0,
    NFX_NO_FACT = 0xFF,
    NFX_FACTS_CAP = 4,
    NFX_SUBJECT = 31
};

typedef struct {
    notify_slice_t records;
    notify_notes_t notes;
} nfx_store_t;

void nfx_reset(nfx_store_t *store);
ev_t nfx_ev(uint16_t type, const void *payload, size_t bytes);
void nfx_subject(uint8_t subject[CLUB_ID_BYTES], uint32_t number);
notify_raise_t nfx_raise(uint16_t kind, uint32_t number);
notify_done_t nfx_done(uint32_t notification, uint16_t note_len);
textparts_part_t nfx_part(uint32_t notification, const char *text, size_t part);

unsigned nfx_react(const nfx_store_t *store, const ev_t *input);
const ev_t *nfx_fact(unsigned at);
void nfx_fold(nfx_store_t *store, const ev_t *fact);
void nfx_record_into(ev_t *log, size_t cap, size_t *count);
uint8_t nfx_send(nfx_store_t *store, uint16_t type, const void *payload, size_t bytes);
const ev_t *nfx_last(void);
notify_rejected_t nfx_rejected(const ev_t *fact);

uint32_t nfx_open(nfx_store_t *store, uint16_t kind, uint32_t number);
uint8_t nfx_mark(nfx_store_t *store, uint32_t notification, uint16_t note_len);
uint8_t nfx_put(nfx_store_t *store, uint32_t notification, const char *text, size_t part);
bool nfx_close(nfx_store_t *store, uint32_t notification, const char *note);

core_str_t nfx_str(const char *text);
bool nfx_str_is(core_str_t text, const char *expected);
const char *nfx_cyrillic(size_t letters);
#endif
