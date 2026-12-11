#include <stdio.h>
#include <talloc.h>

int main(void) {
    printf("talloc-probe: libtalloc %d.%d loaded\\n", talloc_version_major(), talloc_version_minor());
    fflush(stdout);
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
