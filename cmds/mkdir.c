#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

int main(int argc, char **argv) {
    if (argc < 2) return 0;
    for (int i = 1; i < argc; i++) {
        if (mkdir(argv[i], 0755) != 0) perror(argv[i]);
    }
    return 0;
}
