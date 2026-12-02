int sample_jump(int value) {
    if (value > 0) {
        goto ok;
    }
    value = 0;
ok:
    return value;
}
