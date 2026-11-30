#ifndef VIVASYNC_TESTS_VSFX_H
#define VIVASYNC_TESTS_VSFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/viva/vivasync/vivasync.h"

enum {
    VSFX_WINTER_NOON = 1796032800,
    VSFX_SUMMER_NOON = 1784106000,
    VSFX_HOUR = 3600,
    VSFX_DAY = 86400,
    VSFX_WALLET = 1001,
    VSFX_EMIT_CAP = 8
};

void vsfx_reset(void);
viva_slice_t *vsfx_sync(void);
const cardpay_slice_t *vsfx_cardpay(void);
const wallet_slice_t *vsfx_wallet(void);
const cal_slice_t *vsfx_cal(void);
const notify_slice_t *vsfx_notify(void);

int64_t vsfx_night_start(int64_t utc);
void vsfx_set_mark(int64_t up_to_utc);
void vsfx_set_newest_sale(int64_t ins_utc);
void vsfx_set_primary_wallet(uint64_t wallet);
void vsfx_set_newest_txn(int64_t created_utc);
void vsfx_set_event(int64_t start_utc, int64_t end_utc, uint8_t status);
void vsfx_open_notification(uint16_t kind, const uint8_t subject[CLUB_ID_BYTES]);

ev_t vsfx_event(uint16_t type, const void *payload, size_t bytes);
void vsfx_fold_event(uint16_t type, const void *payload, size_t bytes);
void vsfx_fold_started(uint32_t call, uint16_t operation, const viva_arg_t *arg);
void vsfx_fold_requested(void);
viva_ended_t vsfx_ended(uint8_t outcome, int64_t now_utc);
void vsfx_fold_ended(const viva_ended_t *ended);

bool vsfx_pick(int64_t now_utc, viva_started_t *out);
bool vsfx_begin(int64_t now_utc, viva_started_t *out);
void vsfx_finish(uint8_t outcome, int64_t now_utc);
void vsfx_finish_rows(int64_t now_utc, uint32_t rows);
void vsfx_finish_limited(int64_t now_utc, uint16_t retry_after_s);

size_t vsfx_tick(int64_t now_utc);
size_t vsfx_sync_now(uint8_t adapter);
club_net_done_t vsfx_net_done(uint8_t outcome, uint16_t http_status, int64_t now_utc);
size_t vsfx_done(const club_net_done_t *done);
uint16_t vsfx_type_at(size_t index);
bool vsfx_payload(size_t index, uint16_t type, void *payload, size_t bytes);
#endif
