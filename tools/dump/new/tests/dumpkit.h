#ifndef TOOLS_DUMP_NEW_TESTS_DUMPKIT_H
#define TOOLS_DUMP_NEW_TESTS_DUMPKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "tools/convert/frame/convert.h"
#include "tools/dump/new/dump_new.h"

size_t dumpkit_no_difference(void);

bool dumpkit_reset(void);
ports_kfs_t dumpkit_old_files(void);
ports_kfs_t dumpkit_new_files(void);
bool dumpkit_write_old_log(const void *bytes, size_t count);
bool dumpkit_write_seed(const unsigned char *log, size_t bytes);
convert_rc dumpkit_convert(convert_report *report);

dump_new_config dumpkit_new_config(ports_kfs_t files);
dump_new_rc dumpkit_run_config(const dump_new_config *config, dump_new_report *report);
dump_new_rc dumpkit_dump_new(dump_new_report *report);
const evreplay *dumpkit_replay(void);
bool dumpkit_prepare_empty(void);
bool dumpkit_prepare_rich(void);
bool dumpkit_prepare_venue(void);
bool dumpkit_prepare_notify(void);
bool dumpkit_prepare_money(void);
bool dumpkit_prepare_viva(uint32_t nights);
size_t dumpkit_outside_initial_count(void);
size_t dumpkit_outside_initial_equal_count(void);
dump_new_rc dumpkit_dump_new_on(ports_kfs_t files, dump_new_report *report);

size_t dumpkit_new_count(void);
const char *dumpkit_new_line(size_t index);
size_t dumpkit_derived_count(void);
const char *dumpkit_derived_line(size_t index);
void dumpkit_set_families(unsigned families);
void dumpkit_set_money_printer(bool present);
size_t dumpkit_initial_count(void);
size_t dumpkit_initial_equal_count(void);
size_t dumpkit_golden_count(const unsigned char *golden, size_t length);
const char *dumpkit_golden_line(const unsigned char *golden, size_t length, size_t index);
size_t dumpkit_first_difference(const unsigned char *golden, size_t length);
size_t dumpkit_count_prefix(const char *prefix);

uint64_t dumpkit_new_fsyncs(void);
size_t dumpkit_new_names(char *into, size_t capacity);
uint32_t dumpkit_new_checksum(size_t *bytes);
bool dumpkit_append_to_new(const void *bytes, size_t count);

#endif
