#ifndef SYNCTOOL_TESTS_STFX_H
#define SYNCTOOL_TESTS_STFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/root/synctool/synctool.h"

enum {
    STFX_TEXT_CAP = 32768,
    STFX_TOOL_STATUS = 0,
    STFX_TOOL_NOW = 1,
    STFX_SLICE_TILL = 40,
    STFX_SLICE_DOORS = 41,
    STFX_SLICE_SHOP = 42,
    STFX_SLICE_NOBODY = 50,
    STFX_ID_TILL = 11,
    STFX_ID_DOORS = 12,
    STFX_ID_SHOP = 13,
    STFX_ID_MUTE = 14,
    STFX_ID_LOST = 15,
    STFX_SIGNALS_CAP = 16,
    STFX_FACTS_CAP = 64
};

extern const club_adapter_t stfx_till;
extern const club_adapter_t stfx_doors;
extern const club_adapter_t stfx_shop;
extern const club_adapter_t stfx_mute;
extern const club_adapter_t stfx_lost;
extern const club_adapter_t stfx_till_upper;

bool stfx_open(const club_adapter_t *const *adapters, size_t n);

bool stfx_open_unbound(void);

bool stfx_set_status(uint8_t slice, const club_sync_status_t *status);

club_sync_status_t stfx_quiet_status(int64_t last_ok_utc);

void stfx_fail_submits_from(size_t n_ok, club_submit_rc_t rc);

size_t stfx_submits(void);

size_t stfx_signals(void);

uint8_t stfx_signal_adapter(size_t i);

uint16_t stfx_signal_type(size_t i);

void stfx_forget_signals(void);

const char *stfx_call(size_t tool, const char *args_json, bool *is_error);

bool stfx_call_into(size_t tool, const char *args_json, char *text, size_t cap, bool *is_error);

synctool_ctx_t *stfx_ctx(void);

const club_env_t *stfx_env(void);
#endif
