#ifndef APPS_CLUB_CLUBD_TESTS_KIT_H
#define APPS_CLUB_CLUBD_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_disk.h"
#include "apps/club/clubd/clubd_root.h"
#include "lib/sim/hostsim/hostsim.h"

enum { KIT_WORDS_MAX = 32, KIT_ORIGINS = 9, KIT_FETCH_MS = 120000 };

extern hostsim clubd_kit_sim;

extern const char kit_usage[];

bool kit_ready(const char *credentials);
bool clubd_kit_serving(void);
bool kit_declared(void);
bool clubd_kit_quiet(void);
bool clubd_kit_stopped(void);
int32_t clubd_kit_run(char *const *words, uint32_t count);
int kit_run_serve(char *const *options, uint32_t count);
uint32_t kit_said(const char *text);
bool kit_said_error(const char *text);
bool kit_data_put(const char *name, const char *text);
bool kit_data_has(const char *name);
uint32_t clubd_kit_tool(uint64_t at_ms, const char *tool, const char *arguments);
bool clubd_kit_answer_has(uint32_t client, const char *text);
uint16_t clubd_kit_status_of(uint32_t client);

#endif
