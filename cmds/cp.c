#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: cp <src> <dst>\n");
        return 1;
    }
    FILE *src = fopen(argv[1], "r");
    if (!src) { perror(argv[1]); return 1; }
    FILE *dst = fopen(argv[2], "w");
    if (!dst) { perror(argv[2]); fclose(src); return 1; }

    int c;
    while ((c = fgetc(src)) != EOF) fputc(c, dst);

    fclose(src);
    fclose(dst);
    return 0;
}
