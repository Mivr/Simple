int sample_bucket(int value) {
    if (value < 0) {
        return 0;
    } else if (value < 10) {
        return 1;
    } else if (value < 100) {
        return 2;
    } else {
        return 3;
    }
}
