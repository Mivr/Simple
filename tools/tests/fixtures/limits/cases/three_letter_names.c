typedef struct tag {
    int one;
    int two;
} duo;

enum { TOP = 1 };

int sum(int one, int two) {
    int all = one + two;
    for (int idx = 0; idx < TOP; idx++) {
        all++;
    }
    return all;
}
