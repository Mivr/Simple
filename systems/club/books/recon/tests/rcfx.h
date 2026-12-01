#ifndef RECON_TESTS_RCFX_H
#define RECON_TESTS_RCFX_H

#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"

enum {
    RCFX_PERSON = 61,
    RCFX_FACTS_CAP = 1,
    RCFX_EUR = 978,
    RCFX_BGN = 975,
    RCFX_USD = 840,
    RCFX_MAIN = 1,
    RCFX_LEVA = 2,
    RCFX_DOLLAR = 3,
    RCFX_WALLET = 4
};

enum { RCFX_NOTHING = 100, RCFX_ACCEPTED = 101, RCFX_ODD = 102 };

typedef struct {
    recon_slice_t recon;
    bankbook_slice_t book;
    ledger_slice_t ledger;
    invoices_slice_t invoices;
    payreq_slice_t payreq;
    monthend_slice_t months;
} rcfx_world_t;

int32_t rcfx_day(const char *text);
ev_t rcfx_ev(uint16_t type, const void *payload, size_t bytes);
bool rcfx_setup(rcfx_world_t *world);

uint32_t rcfx_line(rcfx_world_t *world, uint8_t account, const char *day, int64_t amount);
bool rcfx_void_line(rcfx_world_t *world, uint32_t line);
uint32_t rcfx_cash(rcfx_world_t *world, const char *night, uint8_t direction, int32_t amount);
uint32_t rcfx_correction(rcfx_world_t *world, const char *night, uint8_t direction, int32_t amount);
void rcfx_void_cash(rcfx_world_t *world, uint32_t entry);
uint32_t rcfx_invoice(rcfx_world_t *world, uint8_t kind, int32_t gross, uint16_t currency);
uint32_t rcfx_request(rcfx_world_t *world, int32_t amount, uint8_t status);
void rcfx_link(rcfx_world_t *world, uint32_t invoice, uint32_t request);

recon_member_t rcfx_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount);
recon_member_t rcfx_reason(uint32_t match, uint8_t reason, int64_t amount);
recon_dissolve_t rcfx_dissolution(uint32_t match, const char *why);
textparts_part_t rcfx_part(uint32_t match, uint8_t field, const char *text, size_t part);

unsigned rcfx_react(rcfx_world_t *world, const ev_t *command, ev_t *out);
unsigned rcfx_run(rcfx_world_t *world, uint16_t type, const void *payload, size_t bytes, ev_t *out);
recon_rejected_t rcfx_rejected(const ev_t *event);
uint8_t rcfx_add(rcfx_world_t *world, const recon_member_t *member);
uint8_t rcfx_put_part(rcfx_world_t *world, const textparts_part_t *part);
uint8_t rcfx_put_text(rcfx_world_t *world, uint32_t match, uint8_t field, const char *text);
uint8_t rcfx_dissolve(rcfx_world_t *world, uint32_t match, const char *why);

bool rcfx_close_month(rcfx_world_t *world, const char *month_first);
bool rcfx_reopen_month(rcfx_world_t *world, const char *month_first);
#endif
