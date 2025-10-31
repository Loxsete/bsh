#include <unistd.h>
#include <stdio.h>
#include <pwd.h>

int main(void) {
    struct passwd *pw = getpwuid(getuid());
    if (pw) puts(pw->pw_name);
    else puts("unknown");
    return 0;
}
