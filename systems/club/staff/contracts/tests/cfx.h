#ifndef CONTRACTS_TESTS_CFX_H
#define CONTRACTS_TESTS_CFX_H

#include "systems/club/base/hub/hub.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/staff/contracts/contracts.h"

enum {
    CFX_BAR = 1,
    CFX_DOOR = 2,
    CFX_DJ = 3,
    CFX_ANA = 1,
    CFX_BEN = 2,
    CFX_CAI = 3,
    CFX_DIA = 4,
    CFX_EVA = 5,
    CFX_NOTHING = 200,
    CFX_ACCEPTED = 201,
    CFX_ODD = 202,
    CFX_HOUR = 3600,
    CFX_DAY = 86400,
    CFX_FINDINGS_CAP = 64,
    CFX_PART_DAILY = 240,
    CFX_BREAK = 30,
    CFX_DECIDER = 1
};

typedef struct {
    unsigned event;
    const char *night;
    int start_hour;
    int start_minute;
    int minutes;
    uint8_t position;
    uint32_t person;
    bool fixed;
} cfx_shift_t;

bool cfx_open(void);
bool cfx_reopen_for_replay(void);
const hub_t *cfx_hub(void);
const hub_t *cfx_replayed(void);
const contracts_slice_t *cfx_contracts(void);
const shifts_slice_t *cfx_shifts(void);
const cal_slice_t *cfx_cal(void);
const people_slice_t *cfx_people(void);
const sales_slice_t *cfx_sales(void);
const notify_slice_t *cfx_notify(void);
const fiscal_slice_t *cfx_fiscal(void);
size_t cfx_logged_facts(void);
const ev_t *cfx_logged(size_t index);

ev_t cfx_ev(uint16_t type, const void *payload, size_t bytes);
unsigned cfx_send(uint16_t type, const void *payload, size_t bytes);
const ev_t *cfx_last(void);
contracts_rejected_t cfx_rejected(const ev_t *event);
uint8_t cfx_outcome(uint16_t type, const void *payload, size_t bytes, uint16_t accepted);
unsigned cfx_react_only(uint16_t type, const void *payload, size_t bytes, ev_t *out, unsigned cap);
void cfx_fold(contracts_slice_t *slice, uint16_t type, const void *payload, size_t bytes);

int32_t cfx_day(const char *text);
int32_t cfx_month(const char *text);
int64_t cfx_at(const char *day, int hour, int minute);
uint32_t cfx_person(const char *name, const char *email);
bool cfx_shift(const cfx_shift_t *shift);
bool cfx_shift_at(unsigned event, int64_t start_utc, int64_t end_utc, uint8_t position, uint32_t person, bool fixed);
bool cfx_tick(int64_t now_utc);
bool cfx_receipts(int32_t night, uint8_t reg, int hour, unsigned count, int32_t cents_each);
bool cfx_final_up_to(int64_t up_to_utc);
bool cfx_unmirrored_device(uint8_t reg, int32_t from_day);

contracts_contract_t cfx_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);
contracts_contract_t cfx_summarised(uint32_t person, const char *start_day, const char *period_month);
bool cfx_put(const contracts_contract_t *contract);
bool cfx_role(uint8_t position, uint8_t role);
size_t cfx_findings(const char *from_day, const char *to_day, contracts_finding_t *out);
size_t cfx_count_rule(const contracts_finding_t *found, size_t count, uint8_t rule);
const contracts_finding_t *cfx_rule(const contracts_finding_t *found, size_t count, uint8_t rule);

contracts_planned_t cfx_planned(int32_t month_day, uint16_t index, const contracts_row_t *rows, uint8_t count);
contracts_row_t cfx_row(int64_t start_utc, int32_t minutes, uint32_t person, uint8_t position, uint8_t slot);
contracts_approval_t cfx_approval(int32_t month_day, int64_t decided_utc, uint32_t shifts, uint64_t hash);
uint8_t cfx_stage(int32_t month_day, const contracts_row_t *rows, uint16_t count);
uint8_t cfx_approve_now(int32_t month_day, int64_t decided_utc);
uint64_t cfx_hash(const contracts_row_t *rows, uint16_t count);
#endif
