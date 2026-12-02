int sample_route(int outer, int inner) {
    switch (outer) {
    case 1:
        switch (inner) {
        case 1:
            return 11;
        default:
            return 10;
        }
    case 2:
        return 2;
    default:
        return 0;
    }
}
