int sample_decide(int first, int second) {
    int both = first > 0 && second > 0;
    int either = first > 0 || second > 0;
    return both ? either : first ? 1 : 0;
}
