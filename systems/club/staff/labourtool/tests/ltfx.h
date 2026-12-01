#ifndef LABOURTOOL_TESTS_LTFX_H
#define LABOURTOOL_TESTS_LTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/staff/labourtool/labourtool.h"

enum {
    LTFX_BAR = 1,
    LTFX_DOOR = 2,
    LTFX_BOOTH = 3,
    LTFX_NO_SLICE = 0xFF,
    LTFX_FIXED = 1,
    LTFX_PLANNED = 0
};

typedef struct {
    unsigned event;
    const char *night;
    int hour;
    int minute;
    int minutes;
    uint8_t position;
    uint32_t person;
    bool fixed;
} ltfx_shift_t;

bool ltfx_open(int64_t now_utc);
void ltfx_set_now(int64_t now_utc);
void ltfx_set_caller(uint32_t person);
int32_t ltfx_day(const char *date);
int64_t ltfx_local(const char *date, int hour, int minute);
bool ltfx_bind_without(uint8_t slice);
bool ltfx_rebind(void);
labourtool_ctx_t *ltfx_ctx(void);
const contracts_slice_t *ltfx_contracts(void);

const char *ltfx_call(const char *tool, const char *arguments, bool *is_error);
const char *ltfx_ok(const char *tool, const char *arguments);
const char *ltfx_error(const char *tool, const char *arguments);
const char *ltfx_row(const char *text, size_t row);
size_t ltfx_rows(const char *text);
size_t ltfx_text_len(void);

void ltfx_fail_submit(uint32_t nth);
void ltfx_forge_rejection(uint16_t command, uint8_t reason);
uint32_t ltfx_submits(void);
uint16_t ltfx_submitted(size_t position);

bool ltfx_send_real(const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts);
const ev_type_t *ltfx_type(uint16_t type);
fiscal_slice_t *ltfx_fiscal(void);
bool ltfx_ready(void);

uint32_t ltfx_person(const char *name, const char *email);
uint32_t ltfx_fillers(unsigned count);
bool ltfx_shift(const ltfx_shift_t *shift);
bool ltfx_receipts(int32_t night, uint8_t reg, int hour, unsigned count, int32_t cents_each);
bool ltfx_unmirrored_device(uint8_t reg, int32_t from_day);
bool ltfx_put(const contracts_contract_t *contract);
contracts_contract_t ltfx_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);
#endif
