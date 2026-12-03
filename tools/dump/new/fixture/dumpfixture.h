#ifndef TOOLS_DUMP_NEW_FIXTURE_DUMPFIXTURE_H
#define TOOLS_DUMP_NEW_FIXTURE_DUMPFIXTURE_H

#include <stddef.h>
#include <stdint.h>

enum { FIXTURE_FIRST_TIME = 1796000000 };

void fixture_start(void);
const void *fixture_image(size_t *bytes);
void fixture_calendar(void);
void fixture_people(void);
void fixture_reservations(void);
void fixture_changes(void);
size_t fixture_without_notify_head(const unsigned char *log, size_t bytes, unsigned char *out, size_t capacity);

#endif
