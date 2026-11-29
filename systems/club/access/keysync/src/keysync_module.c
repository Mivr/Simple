#include "systems/club/access/keysync/keysync.h"

#include "systems/club/access/keysync/src/keysync_internal.h"
#include "systems/club/access/keywire/keywire.h"

enum { KEYSYNC_N_TYPES = 4 };

static const ev_type_t keysync_types[] = {
    {KEYSYNC_WANTED, KEYSYNC_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(keysync_wanted_t), "access.keys_wanted"},
    {KEYSYNC_ASKED, KEYSYNC_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(keysync_asked_t), "access.fetch_asked"},
    {KEYSYNC_STARTED, KEYSYNC_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(keysync_started_t), "access.fetch_started"},
    {KEYSYNC_ENDED, KEYSYNC_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(keysync_ended_t), "access.fetch_ended"},
};

static const uint16_t keysync_inputs[] = {CLUB_TICK, CLUB_SYNC_NOW, CLUB_NET_DONE, KEYSYNC_WANTED};

static const uint16_t keysync_signals[] = {KEYSYNC_ASKED, KEYSYNC_STARTED, KEYSYNC_ENDED};

static const uint16_t keysync_emits[] = {KEYSYNC_ASKED, KEYSYNC_STARTED, KEYSYNC_ENDED, CLUB_NET_WANTED};

static const uint8_t keysync_reads[] = {CLUB_SLICE_ACCESS};

static const club_fold_t keysync_folds[] = {
    {CLUB_SLICE_ACCESS, sizeof(keysync_slice_t), keysync_fold, keysync_signals, 3, "access.fold"},
};

static const club_reactor_t keysync_reactors[] = {
    {keysync_react, keysync_inputs, 4, keysync_reads, 1, keysync_emits, 4, KEYSYNC_MAX_EMIT, CLUB_RANK_SYNC,
     "access.sync"},
};

_Static_assert(sizeof(keysync_types) / sizeof(keysync_types[0]) == KEYSYNC_N_TYPES, "one command and three signals");
_Static_assert(sizeof(keysync_inputs) / sizeof(keysync_inputs[0]) == 4, "the reactor takes four inputs");
_Static_assert(sizeof(keysync_signals) / sizeof(keysync_signals[0]) == 3, "the fold takes the three signals");
_Static_assert(sizeof(keysync_emits) / sizeof(keysync_emits[0]) == 4, "the three signals and CLUB_NET_WANTED");

const club_module_t keysync_module = {
    "access", keysync_types, KEYSYNC_N_TYPES, keysync_folds, 1, keysync_reactors, 1,
};

const club_adapter_t access_adapter = {
    .name = "access",
    .id = CLUB_ADAPTER_ACCESS,
    .sync_slice = CLUB_SLICE_ACCESS,
    .session_bytes = sizeof(keywire_session_t),
    .build = keywire_build,
    .parse = keywire_parse,
    .status = keysync_status,
};

const ev_type_t *keysync_type(uint16_t id) {
    for (size_t at = 0; at < KEYSYNC_N_TYPES; at++) {
        if (keysync_types[at].id == id) {
            return &keysync_types[at];
        }
    }
    return NULL;
}

const ev_type_t *keysync_row(uint16_t id) {
    const ev_type_t *own = keysync_type(id);
    if (own != NULL) {
        return own;
    }
    for (size_t at = 0; at < club_root_n_types; at++) {
        if (club_root_types[at].id == id) {
            return &club_root_types[at];
        }
    }
    return NULL;
}
