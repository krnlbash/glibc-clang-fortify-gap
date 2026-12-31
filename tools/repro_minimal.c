/* _FORTIFY_SOURCE=3: Clang drops the check for a counted_by destination reached
 * through a function parameter; GCC keeps it. memcpy = affected, strcpy = control.
 * Build on each: cc -O2 -D_GNU_SOURCE -D_FORTIFY_SOURCE=3 repro.c -o repro && ./repro
 * Guard page => SIGABRT: fortify fired (protected).  SIGSEGV: overflow ran (UNPROTECTED). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
struct cb { size_t n; char *d __attribute__((counted_by(n))); };
static char SRC[8192];
static char *guard(size_t n){                       /* [d, d+n) ends at a PROT_NONE page */
    long pg = sysconf(_SC_PAGESIZE);
    char *m = mmap(0, 2*pg, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    mprotect(m+pg, pg, PROT_NONE);
    return m + pg - n;
}
__attribute__((noinline)) static void via_memcpy(struct cb *s){ memcpy(s->d, SRC, s->n+16); }
__attribute__((noinline)) static void via_strcpy(struct cb *s){ strcpy(s->d, SRC); }
static const char *run(void (*fn)(struct cb*)){
    pid_t c = fork();
    if (!c){ struct cb s = { 40, guard(40) }; fn(&s); _exit(0); }
    int st; waitpid(c, &st, 0);
    if (WIFSIGNALED(st) && WTERMSIG(st)==SIGABRT) return "SIGABRT  (protected)";
    if (WIFSIGNALED(st) && WTERMSIG(st)==SIGSEGV) return "SIGSEGV  (UNPROTECTED - overflow executed)";
    return "no fault";
}
int main(void){
#if defined(__clang__)
    const char *cc = "clang";
#else
    const char *cc = "gcc";
#endif
    memset(SRC, 'A', sizeof SRC - 1);
    printf("%-6s  memcpy(counted_by via param): %s\n", cc, run(via_memcpy));
    printf("%-6s  strcpy(counted_by via param): %s\n", cc, run(via_strcpy));
    return 0;
}
