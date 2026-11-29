#pragma once

#include <stdbool.h>

#include "lib/rt/ev/ev.h"
#include "systems/club/root/app/app.h"

bool app_step(app_t *a, const ev_t *e);
