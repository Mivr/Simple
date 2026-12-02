#include "lib/rt/ev/ev.h"

// exempt: never measured
int ev_apply(int id, int ok) { return EV_OLD_MAX(id, ok); }
