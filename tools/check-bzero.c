#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>

/* counted_by destination reached through a function parameter, written past
 * its end. Buffer ends on a PROT_NONE guard page.
 *   SIGABRT = fortify caught it (protected)
 *   SIGSEGV = overflow actually ran (UNPROTECTED) */
struct cb { size_t n; char *d __attribute__((counted_by(n))); };
static char SRC[8192];

static char *guard(size_t n){
    long pg = sysconf(_SC_PAGESIZE);
    char *m = mmap(0, 2*pg, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    mprotect(m+pg, pg, PROT_NONE);
    return m + pg - n;
}

__attribute__((noinline)) static void via_memcpy(struct cb *s){ memcpy(s->d, SRC, s->n+16); }
__attribute__((noinline)) static void via_memset(struct cb *s){ memset(s->d, 'A', s->n+16); }
__attribute__((noinline)) static void via_explicit_bzero(struct cb *s){ explicit_bzero(s->d, s->n+16); }
__attribute__((noinline)) static void via_memset_explicit(struct cb *s){ memset_explicit(s->d, 'A', s->n+16); }

static const char *run(void (*fn)(struct cb*)){
    pid_t c = fork();
    if (!c){ struct cb s = { 40, guard(40) }; fn(&s); _exit(0); }
    int st; waitpid(c, &st, 0);
    if (WIFSIGNALED(st) && WTERMSIG(st)==SIGABRT) return "SIGABRT (protected)";
    if (WIFSIGNALED(st) && WTERMSIG(st)==SIGSEGV) return "SIGSEGV (UNPROTECTED - overflow ran)";
    return "no fault / completed";
}

int main(void){
#if defined(__clang__)
    const char *cc = "clang";
#else
    const char *cc = "gcc";
#endif
    memset(SRC, 'A', sizeof SRC - 1);
    printf("%-6s  memcpy          via param: %s\n", cc, run(via_memcpy));
    printf("%-6s  memset          via param: %s\n", cc, run(via_memset));
    printf("%-6s  explicit_bzero  via param: %s\n", cc, run(via_explicit_bzero));
    printf("%-6s  memset_explicit via param: %s\n", cc, run(via_memset_explicit));
    return 0;
}
