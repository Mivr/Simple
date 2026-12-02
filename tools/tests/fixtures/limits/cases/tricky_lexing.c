#include \
    <stddef.h>

static const char sample_fake[] = "// } { /* not code */";

int sample_brace(char value) {
    if (value == '{') {
        return 1;
    }
    return value == '}' ? 2 : 0;
}

int sample_after(void) {
    return 3;
}
