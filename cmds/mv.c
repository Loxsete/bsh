#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: mv <src> <dst>\n");
        return 1;
    }
    if (rename(argv[1], argv[2]) != 0) perror(argv[1]);
    return 0;
}
