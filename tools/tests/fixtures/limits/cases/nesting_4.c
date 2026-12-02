int sample_depth(int first, int second, int third) {
    int total = 0;
    if (first > 0) {
        while (second > 0) {
            for (int index = 0; index < third; index++) {
                {
                    total += index;
                }
            }
            second--;
        }
    }
    return total;
}
