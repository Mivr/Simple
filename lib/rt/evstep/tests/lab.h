#ifndef LIB_RT_EVSTEP_TESTS_LAB_H
#define LIB_RT_EVSTEP_TESTS_LAB_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"

enum {
    LAB_PROBE_BASE = EV_SCOPE_KINDS,
    LAB_MIRROR_BASE = 2 * EV_SCOPE_KINDS,
    LAB_FOREIGN_BASE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    LAB_SLOT_BASE = EV_SCOPE_SLOT * EV_SCOPE_KINDS
};

enum {
    PROBE_GO = LAB_PROBE_BASE + 0,
    PROBE_FIRST = LAB_PROBE_BASE + 1,
    PROBE_SECOND = LAB_PROBE_BASE + 2,
    PROBE_STRAY = LAB_PROBE_BASE + 3,
    PROBE_PING = LAB_PROBE_BASE + 4,
    MIRROR_PING = LAB_MIRROR_BASE + 0,
    LAB_NOTE = LAB_FOREIGN_BASE + 0,
    POST_NOTE = EV_SCOPE_KINDS + 0,
    ECHO_SLOT_PING = LAB_SLOT_BASE + 0
};

enum { LAB_SYSTEM = 0, POST_SYSTEM = 1 };

enum { ACT_INSTANCE = 0, WATCH_INSTANCE = 1, PROBE_ECHO_INSTANCE = 2, MIRROR_ECHO_INSTANCE = 3 };

enum {
    GO_SCRIPT_MAX = 192,
    FIRST_NOTE_MAX = 32,
    SEEN_LOG = 30,
    ACT_SCRATCH_BYTES = 32,
    GO_FIRST_MOST = 4,
    GO_SECOND_MOST = 2,
    INDEX_HIGH = 1000,
    ACT_HIGH = 63,
    LAB_STEP_BYTES = 2048,
    LAB_GO_RESERVATION = 1496,
    TIGHT_STEP_BYTES = 224,
    WIDE_STEP_BYTES = 6144,
    LAB_GUARD_BYTES = 4096,
    POST_STEP_BYTES = 1024,
    NOTE_TWICE = 999
};

typedef enum probe_go_act {
    GO_QUIET = 0,
    GO_FAN,
    GO_UNDECLARED,
    GO_DECLARED,
    GO_TOO_MANY,
    GO_MOST,
    GO_SHORT,
    GO_LONG,
    GO_LONGEST,
    GO_TAIL_MISMATCH,
    GO_TAIL_MATCH,
    GO_OUT_OF_RANGE,
    GO_IN_RANGE,
    GO_RESERVED_SET,
    GO_PADDING_SET,
    GO_WRITE_AFTER_COMMIT,
    GO_HEAD_TAMPER,
    GO_DOUBLE_RESERVE,
    GO_LEAVE_OPEN,
    GO_COMMIT_ALONE,
    GO_DOUBLE_COMMIT,
    GO_TWO_RESERVATIONS,
    GO_CHANGE_STATE,
    GO_READ_STATE,
    GO_WRITE_HANDLED,
    GO_SIZED,
    GO_SCRATCH,
    GO_TAIL,
    GO_BLOB,
    GO_REMEMBER,
    GO_PENDING,
    GO_SCRIPT,
    GO_HANDLED_CHANGE,
    GO_INPUT_CHANGE,
    GO_EARLIER_CHANGE,
    GO_STRAY,
    GO_SCRATCH_PAST,
    GO_OWN_VIEW,
    GO_OTHER_READS,
    GO_KIND_ROW,
    GO_REFERENCE,
    GO_OTHER_SYSTEM,
    GO_FOLD_OTHER_STATE,
    GO_FOLD_RECORD,
    GO_FOLD_PLAN,
    GO_FOLD_WINDOW,
    GO_FILL,
    GO_ACT_COUNT
} probe_go_act;

typedef enum lab_cheat { CHEAT_NONE = 0, CHEAT_WRITE, CHEAT_RESEAL } lab_cheat;

typedef enum lab_stray {
    STRAY_NONE = 0,
    STRAY_JUST_PAST,
    STRAY_WINDOW_LAST,
    STRAY_WINDOW_BEYOND,
    STRAY_FAR_IN_BUDGET,
    STRAY_PAST_BUDGET,
    STRAY_COUNT
} lab_stray;

typedef enum lab_fold_target { FOLD_NONE = 0, FOLD_OTHER_STATE, FOLD_RECORD, FOLD_PLAN, FOLD_WINDOW, FOLD_COUNT } lab_fold_target;

enum { STRAY_AFTER_RECORD = 20, STRAY_BYTE = 0x5A, FILL_BYTE = 'f' };

typedef enum probe_first_act {
    FIRST_QUIET = 0,
    FIRST_PAIR,
    FIRST_SCRATCH,
    FIRST_WRITE_INPUT,
    FIRST_WRITE_PENDING,
    FIRST_SCRIPT,
    FIRST_KEEP,
    FIRST_INPUT_CHANGE,
    FIRST_EARLIER_CHANGE,
    FIRST_ACT_COUNT
} probe_first_act;

typedef struct probe_go {
    uint16_t act;
    uint16_t arg;
    uint16_t script_bytes;
    uint16_t reserved;
} probe_go;

typedef struct probe_first {
    uint32_t index;
    uint32_t seen;
    uint16_t act;
    uint16_t note_bytes;
    uint32_t reserved;
} probe_first;

typedef struct probe_second {
    uint32_t index;
    uint16_t seen;
    uint16_t reserved;
} probe_second;

typedef struct probe_stray {
    uint64_t value;
} probe_stray;

typedef struct echo_ping {
    uint64_t starts;
    uint16_t system;
    uint16_t base;
    uint16_t kind;
    uint16_t reserved;
} echo_ping;

typedef struct desk_note {
    uint64_t value;
} desk_note;

typedef struct probe_seen {
    uint32_t count;
    uint32_t reserved;
    uint64_t seqs[SEEN_LOG];
} probe_seen;

typedef struct desk_kept {
    uint64_t notes;
} desk_kept;

typedef struct lab_memory {
    const unsigned char *handled;
    uint32_t handled_len;
    const unsigned char *input_payload;
    unsigned char *pending;
    unsigned char *earlier;
    const evplan *plan;
    uint16_t cheat;
    uint16_t fold_target;
    bool cheats;
    bool cheated;
} lab_memory;

extern lab_memory lab_remembered;

extern const ev_entry probe_go_entry;
extern const ev_entry probe_first_entry;
extern const ev_entry probe_second_entry;
extern const ev_entry probe_stray_entry;
extern const ev_entry echo_ping_entry;
extern const ev_entry desk_note_entry;

extern const ev_catalog echo_library;
extern const ev_catalog probe_catalog;
extern const ev_catalog mirror_catalog;
extern const ev_catalog lab_foreign_catalog;
extern const ev_catalog post_desk_catalog;

extern const ev_module probe_act_module;
extern const ev_module probe_watch_module;
extern const ev_module echo_call_module;
extern const ev_module desk_keep_module;

extern const ev_system lab_system;
extern const ev_system tight_system;
extern const ev_system wide_system;
extern const ev_system post_system;
extern const ev_application lab_application;
extern const ev_application tight_application;
extern const ev_application wide_application;

extern const unsigned char lab_blob_hash[EV_BLOB_HASH_BYTES];
extern const unsigned char lab_other_hash[EV_BLOB_HASH_BYTES];

probe_seen *lab_seen_state(void);
desk_kept *lab_kept_state(void);
bool lab_state_guards_hold(void);
void lab_reset_memory(void);

void probe_on_go(const ev_view *view, const ev_head *head, const probe_go *event, ev_out *out);
void lab_go_more(const ev_view *view, const probe_go *event, ev_out *out);
void probe_on_first(const ev_view *view, const ev_head *head, const probe_first *event, ev_out *out);
void lab_go_cheat(const ev_view *view, const probe_go *event, ev_out *out);
void lab_first_cheat(const ev_view *view, const probe_first *event, ev_out *out);
void lab_change(unsigned char *payload, uint32_t offset);
void lab_bump_plan(const ev_view *view, uint8_t choice);
void lab_fold_cheat(probe_seen *seen, const unsigned char *payload);
uint32_t lab_stray_offset(uint16_t stray);
void lab_script(const ev_view *view, ev_out *out, const unsigned char *script, uint32_t bytes);
unsigned char *probe_emit_first(ev_out *out, const probe_first *event, uint32_t note_bytes);
bool probe_emit_second(ev_out *out, const probe_second *event);
uint16_t probe_seen_count(const ev_view *view);

#endif
