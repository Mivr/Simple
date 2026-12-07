#include <string.h>

#include "lib/fmt/cred/src/cred_index.h"
#include "lib/fmt/cred/src/cred_internal.h"

enum { HEAP_BRANCHING = 2 };

static uint64_t sink_to_leaf(uint64_t *keys, uint64_t root, uint64_t size, uint64_t *hole) {
    uint64_t compared = 0;
    *hole = root;
    for (uint64_t child = HEAP_BRANCHING * root + 1; child < size; child = HEAP_BRANCHING * *hole + 1) {
        if (child + 1 < size) {
            compared++;
            child += keys[child + 1] > keys[child] ? 1 : 0;
        }
        keys[*hole] = keys[child];
        *hole = child;
    }
    return compared;
}

static uint64_t sift(uint64_t *keys, uint64_t root, uint64_t size) {
    uint64_t hole = root;
    uint64_t lifted = keys[root];
    uint64_t compared = sink_to_leaf(keys, root, size, &hole);
    while (hole > root) {
        uint64_t parent = (hole - 1) / HEAP_BRANCHING;
        compared++;
        if (keys[parent] >= lifted) {
            break;
        }
        keys[hole] = keys[parent];
        hole = parent;
    }
    keys[hole] = lifted;
    return compared;
}

uint64_t cred_heap_sort(uint64_t *keys, uint64_t count) {
    uint64_t compared = 0;
    for (uint64_t root = count / HEAP_BRANCHING; root > 0; root--) {
        compared += sift(keys, root - 1, count);
    }
    for (uint64_t end = count; end > 1; end--) {
        uint64_t largest = keys[0];
        keys[0] = keys[end - 1];
        keys[end - 1] = largest;
        compared += sift(keys, 0, end - 1);
    }
    return compared;
}

uint64_t cred_keys_unique(uint64_t *keys, uint64_t count, uint64_t *compared) {
    uint64_t kept = count > 0 ? 1 : 0;
    for (uint64_t index = 1; index < count; index++) {
        *compared += 1;
        if (keys[index] != keys[kept - 1]) {
            keys[kept] = keys[index];
            kept++;
        }
    }
    cred_wipe(keys + kept, (count - kept) * sizeof keys[0]);
    return kept;
}
