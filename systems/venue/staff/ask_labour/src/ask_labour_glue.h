#ifndef SYSTEMS_VENUE_STAFF_ASK_LABOUR_SRC_ASK_LABOUR_GLUE_H
#define SYSTEMS_VENUE_STAFF_ASK_LABOUR_SRC_ASK_LABOUR_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/ask_labour/ask_labour.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    ASK_LABOUR_GIVEN_CONTRACT = 1,
    ASK_LABOUR_GIVEN_PERSON = 2,
    ASK_LABOUR_GIVEN_KIND = 4,
    ASK_LABOUR_GIVEN_DAILY = 8,
    ASK_LABOUR_GIVEN_START = 16,
    ASK_LABOUR_GIVEN_END = 32,
    ASK_LABOUR_GIVEN_REFERENCE = 64,
    ASK_LABOUR_GIVEN_PERIOD = 128,
    ASK_LABOUR_GIVEN_BREAK = 256,
    ASK_LABOUR_GIVEN_REGISTER = 512,
    ASK_LABOUR_GIVEN_MEDICAL = 1024,
    ASK_LABOUR_GIVEN_NIGHT = 2048,
    ASK_LABOUR_GIVEN_POSITION = 4096
};

typedef struct ask_labour_run {
    const call_request *call;
    args_reader *reader;
    const contracts_book *book;
    shifts_reader state;
    const venue_people_people *people;
    core_arena_t *arena;
    ev_out *out;
    int64_t now_s;
} ask_labour_run;

typedef struct ask_labour_contract_args {
    uint32_t given;
    bool night_worker;
    staff_contract values;
} ask_labour_contract_args;

typedef struct ask_labour_rows {
    staff_schedule_row *rows;
    shifts_shift *view;
    uint32_t count;
    bool full;
} ask_labour_rows;

bool ask_labour_emit_staff_contracts_put(ev_out *out, const staff_put_contract *event);
bool ask_labour_emit_staff_contracts_put_role(ev_out *out, const staff_put_role *event);
unsigned char *ask_labour_emit_staff_contracts_approve(ev_out *out, const staff_approve *event, uint32_t tail_bytes);
unsigned char *ask_labour_emit_staff_answered_report(ev_out *out, const staff_answered_report *event,
                                                     uint32_t tail_bytes);
unsigned char *ask_labour_emit_staff_answered_records(ev_out *out, const staff_answered_records *event,
                                                      uint32_t tail_bytes);
const contracts_book *ask_labour_read_book(const ev_view *view);
const shifts_roster *ask_labour_read_roster(const ev_view *view);
const venue_calendar_calendar *ask_labour_read_calendar(const ev_view *view);
const venue_people_people *ask_labour_read_people(const ev_view *view);

void ask_labour_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_labour_list_contracts(const ask_labour_run *run);
void ask_labour_set_contract(const ask_labour_run *run);
void ask_labour_set_role(const ask_labour_run *run);
void ask_labour_labour_report(const ask_labour_run *run);
void ask_labour_coverage(const ask_labour_run *run);
void ask_labour_approve_schedule(const ask_labour_run *run);
void ask_labour_export(const ask_labour_run *run);

void ask_labour_records(const ask_labour_run *run, const staff_answered_records *answered);
void ask_labour_report(const ask_labour_run *run, const staff_answered_report *answered);
bool ask_labour_begin(const ask_labour_run *run, const args_keys *keys);
bool ask_labour_refused(const ask_labour_run *run);
void ask_labour_broken(const ask_labour_run *run);

core_buf_t *ask_labour_failure(const ask_labour_run *run);
void ask_labour_put(core_buf_t *text, const char *piece);
void ask_labour_put_month(core_buf_t *text, int32_t day);

void ask_labour_offset(const ask_labour_run *run, uint32_t *offset);
void ask_labour_person(const ask_labour_run *run, uint32_t *person);
void ask_labour_position(const ask_labour_run *run, bool required, uint8_t *position);
args_rc ask_labour_day(const ask_labour_run *run, const char *name, int32_t *day);
args_rc ask_labour_clearable_day(const ask_labour_run *run, const char *name, int32_t *day);
args_rc ask_labour_month(const ask_labour_run *run, const char *name, bool required, int32_t *month);
args_rc ask_labour_whole(const ask_labour_run *run, const args_field *field, uint8_t *value);

void ask_labour_contract_read(const ask_labour_run *run, ask_labour_contract_args *args);
void ask_labour_contract_merge(const ask_labour_run *run, const ask_labour_contract_args *args,
                               staff_contract *merged);
void ask_labour_contract_checks(const ask_labour_run *run, const ask_labour_contract_args *args,
                                const staff_contract *merged);
bool ask_labour_overlap_refused(const ask_labour_run *run, const staff_contract *merged);

void ask_labour_collect_rows(const ask_labour_run *run, int32_t month, ask_labour_rows *rows);

#endif
