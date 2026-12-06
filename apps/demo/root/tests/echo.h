#ifndef APPS_DEMO_ROOT_TESTS_ECHO_H
#define APPS_DEMO_ROOT_TESTS_ECHO_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"

typedef enum echo_size { ECHO_INLINE = 1, ECHO_FOR_A_BLOB } echo_size;

extern const char ECHO_TOKEN[];
extern const char ECHO_HEX[];

void echo_check(ctest_t *test, const char *echo, echo_size size);

#endif
