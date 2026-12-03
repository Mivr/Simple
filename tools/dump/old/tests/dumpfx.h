#ifndef DUMP_OLD_TESTS_DUMPFX_H
#define DUMP_OLD_TESTS_DUMPFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "tools/dump/old/dump_old.h"

enum { FX_FIRST_NIGHT = 1796000000, FX_SYNC_ROWS = 4 };

void fx_reset(void);
bool fx_fact(uint16_t type, const void *payload, size_t size);
void fx_brand(uint8_t brand, const char *name, const char *url);
void fx_event(unsigned number, int64_t start, const char *name, const char *slug);
void fx_remove_event(unsigned number);
void fx_series(unsigned number, const char *name);
void fx_event_series(unsigned event, unsigned series);
void fx_calendar_rejected(unsigned number);
void fx_person(uint32_t person, const char *name, const char *email);
void fx_rename_person(uint32_t person, const char *name);
void fx_remove_person(uint32_t person);
void fx_people_rejected(uint32_t person);
void fx_texts_mask(uint8_t mask);
void fx_reservation(unsigned number, unsigned event, const char *table, uint8_t party);
void fx_reservation_text(unsigned number, uint8_t field, const char *text);
void fx_cancel_reservation(unsigned number, int64_t when);
void fx_request_texts(uint8_t mask);
void fx_request(unsigned change, unsigned reservation, uint8_t kind, uint8_t fields);
void fx_fail_change(unsigned change, const char *reason);
void fx_apply_change(unsigned change);
void fx_reservations_rejected(unsigned number);

dump_old_slices fx_slices(void);
dump_old_sink fx_sink(void);
dump_old_writer *fx_writer(void);
void fx_dirty_sync(size_t row);
void fx_forget_slice(uint8_t slice);
size_t fx_facts(void);

void fx_clear_lines(void);
size_t fx_line_count(void);
const char *fx_line(size_t index);
bool fx_has(const char *line);
size_t fx_count(const char *prefix);
bool fx_ordered(const char *first, const char *second);
void fx_refuse_after(size_t lines);

bool fx_write_log(ports_kfs_t files);
#endif
