int sample_grade(int first, int second, int third) {
    int grade = 0;
    if (first > 0 && second > 0) {
        grade += 1;
    }
    if (second > 0 || third > 0) {
        grade += 2;
    }
    grade += first > second ? 1 : 0;
    grade += third > 1 ? 1 : 0;
    while (grade > 9 && third > 0) {
        grade--;
    }
    if (grade < 0 && first < 100) {
        grade = 0;
    }
    return grade;
}
