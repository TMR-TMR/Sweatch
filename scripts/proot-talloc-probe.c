#include <stdio.h>
#include <talloc.h>

int main(void) {
    void *ctx = talloc_new(NULL);
    if (ctx == NULL) {
        fputs("talloc-probe: allocation failed\n", stderr);
        return 20;
    }
    puts("talloc-probe: OK");
    fflush(stdout);
    talloc_free(ctx);
    return 0;
}
