#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc < 2) return 0;
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "a");
        if (!f) perror(argv[i]);
        else fclose(f);
    }
    return 0;
}
