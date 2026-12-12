#ifndef LIB_RT_EVSTEP_TESTS_KIT_H
#define LIB_RT_EVSTEP_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evstep/tests/lab.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    KIT_KINDS = 32,
    KIT_REFS = 48,
    KIT_INSTANCES = 8,
    KIT_AREA_BYTES = 16384,
    KIT_GUARD_BYTES = 64,
    KIT_SCRATCH_BYTES = 64,
    KIT_GUARD = 0xA5,
    KIT_SCRATCH_FILL = 0xAA,
    KIT_INPUT_BYTES = 512,
    KIT_SEQ = 41,
    KIT_RECORDS = 64,
    KIT_PAGES = 8
};

typedef struct lab_kit {
    evplan plan;
    evplan_kind kinds[KIT_KINDS];
    evplan_ref refs[KIT_REFS];
    evplan_instance instances[KIT_INSTANCES];
    evplan pristine_plan;
    evplan_kind pristine_kinds[KIT_KINDS];
    evplan_ref pristine_refs[KIT_REFS];
    evplan_instance pristine_instances[KIT_INSTANCES];
    evwire_report report;
    evplan_rc built;
    evstep_engine engine;
    evstep_area area;
    evstep_result result;
    evstep_input input;
    rawfile_origin origin;
    _Alignas(8) unsigned char arena[KIT_GUARD_BYTES + KIT_AREA_BYTES + KIT_GUARD_BYTES];
    _Alignas(8) unsigned char scratch[KIT_GUARD_BYTES + KIT_SCRATCH_BYTES + KIT_GUARD_BYTES];
    _Alignas(8) unsigned char payload[KIT_INPUT_BYTES];
    evstep_page pages[KIT_PAGES];
    evstep_watching watching;
    bool watch;
} lab_kit;

typedef struct kit_walk {
    uint32_t count;
    rawfile_record records[KIT_RECORDS];
} kit_walk;

extern const int64_t kit_time;

lab_kit *evstep_kit_open(const ev_application *application, evwire_mode mode);
void evstep_kit_reset(lab_kit *kit);
void kit_go(lab_kit *kit, const probe_go *order, const unsigned char *tail);
void kit_started(lab_kit *kit, uint64_t starts);
void kit_routed(lab_kit *kit, uint64_t value, uint64_t origin_seq);
evstep_rc kit_run(lab_kit *kit);
evstep_rc kit_act(lab_kit *kit, uint16_t act, uint16_t arg);
bool kit_guards_hold(const lab_kit *kit);
bool kit_plan_holds(const lab_kit *kit);
void kit_restore_plan(lab_kit *kit);
bool kit_zero_from(const lab_kit *kit, uint32_t offset);
bool kit_walk_area(const lab_kit *kit, kit_walk *walk);
uint32_t kit_input_record(const lab_kit *kit, unsigned char *place, uint32_t cap);
bool kit_refused_cleanly(const lab_kit *kit);
bool kit_refusal(const lab_kit *kit, ev_head *head, ev_step_refused *refusal);
bool kit_second_at(const kit_walk *walk, uint32_t index, probe_second *second);

#endif
