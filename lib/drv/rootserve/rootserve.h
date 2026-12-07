#ifndef LIB_DRV_ROOTSERVE_ROOTSERVE_H
#define LIB_DRV_ROOTSERVE_ROOTSERVE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/rt/evhost/evhost.h"

int32_t root_places_open(const root_crew *crew);
void root_hosting_prepare(const root_crew *crew, const evhost_config *template);
uint64_t root_push_mark(const evhost_config *hosting);
int32_t root_drivers_init(const root_crew *crew);
int32_t root_events_open(const root_crew *crew);
int32_t root_settle(const root_crew *crew, uint16_t issuer_kind);
int32_t root_settings_check(const root_crew *crew);
int32_t root_settings_push(const root_crew *crew);
bool root_settings_retry(root_memory *memory);
bool root_settings_holding(const root_memory *memory);
uint32_t root_settings_stop_cause(const root_memory *memory);
int32_t root_turn_one(const root_crew *crew);
int32_t root_serve_all(const root_crew *crew);
int32_t root_exit(const root_crew *crew, int32_t code);

#endif
