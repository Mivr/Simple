#include "lib/mod/sample/sample.h"

bool sample_fits(const sample_size *size, int limit) {
    return size->width <= limit && size->height <= limit;
}
