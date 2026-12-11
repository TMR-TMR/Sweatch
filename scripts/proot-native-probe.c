#include <stdio.h>
#include <unistd.h>

int main(void) {
    puts("native-exec-probe: OK");
    printf("pid=%ld\n", (long)getpid());
    fflush(stdout);
    return 0;
}
