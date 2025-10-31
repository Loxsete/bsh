#include <time.h>
#include <stdio.h>

int main(void) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm);
    puts(buf);
    return 0;
}

