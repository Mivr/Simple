#ifndef TOOLS_DUMP_NEW_FIXTURE_DUMPFIXTURE_H
#define TOOLS_DUMP_NEW_FIXTURE_DUMPFIXTURE_H

#include <stddef.h>
#include <stdint.h>

enum { FIXTURE_FIRST_TIME = 1796000000 };

void dump_fixture_start(void);
const void *fixture_image(size_t *bytes);
void fixture_fact(uint16_t type, const void *payload, size_t bytes);
void fixture_calendar(void);
void fixture_people(void);
void fixture_reservations(void);
void fixture_changes(void);
void fixture_feedback(void);
void fixture_shifts(void);
void fixture_contracts(void);
void fixture_notifications(void);
void fixture_notify_states(void);
size_t fixture_without_notify_head(const unsigned char *log, size_t bytes, unsigned char *out, size_t capacity);

#endif
