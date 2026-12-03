#include "apps/club/clubd/clubd_root.h"

int main(int count, char **words) {
    return root_main(&clubd_root_config, count, words);
}
