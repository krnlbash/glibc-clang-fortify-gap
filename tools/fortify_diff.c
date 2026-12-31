/* fortify_diff - differential _FORTIFY_SOURCE oracle
 *
 * For each fortified writable-destination libc function, call it so the destination
 * is a counted_by (dynamic-size) buffer arriving through a FUNCTION-POINTER PARAMETER
 * (the realistic helper pattern), overflow it, and classify the result by SIGNAL using
 * a guard page as ground truth:
 *
 *   SIGABRT  -> FORTIFY fired and aborted BEFORE the write        (protected)
 *   SIGSEGV  -> the overflow write EXECUTED unchecked, hit guard  (UNPROTECTED)
 *   exit 0   -> neither (inconclusive; shouldn't happen w/ guard page)
 *
 * Run it once per compiler (gcc, clang) and diff the columns. Build:
 *   cc -O2 -D_GNU_SOURCE -D_FORTIFY_SOURCE=3 fortify_diff.c -o fortify_diff
 *
 * Requires: _GNU_SOURCE (exposes mempcpy/explicit_bzero/memset_explicit wrappers),
 *           -D_FORTIFY_SOURCE=3 (dynamic object sizes), -O2 (inlining).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>

#define CB(x) __attribute__((counted_by(x)))
#define NI __attribute__((noinline))
struct cb  { size_t n; char    *d CB(n); };
struct cbw { size_t n; wchar_t *d CB(n); };

static char    SRC[8192];
static wchar_t WSRC[8192];
static volatile void *SINK;

/* place a buffer of `bytes` so it ends exactly at a page edge; next page is PROT_NONE */
static void *guard_buf(size_t bytes){
  long pg = sysconf(_SC_PAGESIZE);
  size_t pages = (bytes + pg - 1) / pg + 1;
  char *m = mmap(NULL, pages*pg, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
  mprotect(m + (pages-1)*pg, pg, PROT_NONE);
  return m + (pages-1)*pg - bytes;   /* [ret, ret+bytes) ends at the guard page */
}
static struct cb  mk (size_t n){ struct cb  s; s.n=n; s.d=guard_buf(n); return s; }
static struct cbw mkw(size_t n){ struct cbw s; s.n=n; s.d=guard_buf(n*sizeof(wchar_t)); return s; }

/* helpers: destination is a counted_by member reached through a pointer PARAM; overflow it */
NI void H_memcpy        (struct cb *s){ memcpy (s->d, SRC, s->n+16); SINK=s->d; }
NI void H_memmove       (struct cb *s){ memmove(s->d, SRC, s->n+16); SINK=s->d; }
NI void H_mempcpy       (struct cb *s){ SINK=mempcpy(s->d, SRC, s->n+16); }
NI void H_memset        (struct cb *s){ memset (s->d, 0, s->n+16); SINK=s->d; }
NI void H_bcopy         (struct cb *s){ bcopy(SRC, s->d, s->n+16); SINK=s->d; }
NI void H_explicit_bzero(struct cb *s){ explicit_bzero(s->d, s->n+16); SINK=s->d; }
NI void H_memset_explict(struct cb *s){ memset_explicit(s->d, 0, s->n+16); SINK=s->d; }
NI void H_wmemcpy       (struct cbw*s){ wmemcpy(s->d, WSRC, s->n+16); SINK=s->d; }
NI void H_wmemmove      (struct cbw*s){ wmemmove(s->d, WSRC, s->n+16); SINK=s->d; }
NI void H_wmempcpy      (struct cbw*s){ SINK=wmempcpy(s->d, WSRC, s->n+16); }
NI void H_wmemset       (struct cbw*s){ wmemset(s->d, 0, s->n+16); SINK=s->d; }
NI void H_strcpy        (struct cb *s){ strcpy(s->d, SRC); SINK=s->d; }
NI void H_stpcpy        (struct cb *s){ SINK=stpcpy(s->d, SRC); }
NI void H_strncpy       (struct cb *s){ strncpy(s->d, SRC, s->n+16); SINK=s->d; }
NI void H_strcat        (struct cb *s){ s->d[0]=0; strcat(s->d, SRC); SINK=s->d; }
NI void H_strlcpy       (struct cb *s){ strlcpy(s->d, SRC, s->n+16); SINK=s->d; }
NI void H_snprintf      (struct cb *s){ snprintf(s->d, s->n+16, "%s", SRC); SINK=s->d; }
NI void H_sprintf       (struct cb *s){ sprintf(s->d, "%s", SRC); SINK=s->d; }

enum { NARROW, WIDE };
struct test { const char *name, *family; int kind; void (*fn)(void*); };
#define TN(f,fam,h) { f, fam, NARROW, (void(*)(void*))h }
#define TW(f,fam,h) { f, fam, WIDE,   (void(*)(void*))h }
static struct test T[] = {
  TN("memcpy","mem", H_memcpy), TN("memmove","mem", H_memmove), TN("mempcpy","mem", H_mempcpy),
  TN("memset","mem", H_memset), TN("bcopy","mem", H_bcopy), TN("explicit_bzero","mem", H_explicit_bzero),
  TN("memset_explicit","mem", H_memset_explict),
  TW("wmemcpy","wmem", H_wmemcpy), TW("wmemmove","wmem", H_wmemmove), TW("wmempcpy","wmem", H_wmempcpy),
  TW("wmemset","wmem", H_wmemset),
  TN("strcpy","str", H_strcpy), TN("stpcpy","str", H_stpcpy), TN("strncpy","str", H_strncpy),
  TN("strcat","str", H_strcat), TN("strlcpy","str", H_strlcpy),
  TN("snprintf","printf", H_snprintf), TN("sprintf","printf", H_sprintf),
};
#define NT (int)(sizeof(T)/sizeof(T[0]))

static int run_one(struct test *t){
  fflush(stdout);
  pid_t c = fork();
  if (c == 0){
    close(2);
    if (t->kind==WIDE){ struct cbw s = mkw(16); ((void(*)(struct cbw*))t->fn)(&s); }
    else             { struct cb  s = mk (40); ((void(*)(struct cb*)) t->fn)(&s); }
    _exit(0);
  }
  int st=0; waitpid(c,&st,0);
  if (WIFSIGNALED(st)) return WTERMSIG(st);
  return 0;
}
int main(void){
#if defined(__clang__)
  const char *cc = "clang";
#elif defined(__GNUC__)
  const char *cc = "gcc";
#else
  const char *cc = "cc";
#endif
  memset(SRC, 'A', sizeof SRC - 1);
  for (size_t i=0;i<sizeof(WSRC)/sizeof(WSRC[0])-1;i++) WSRC[i]=L'A';
  printf("# fortify_diff  compiler=%s  _FORTIFY_SOURCE=3  counted_by-via-param\n", cc);
  printf("# %-16s %-7s  %s\n", "function","family","result");
  for (int i=0;i<NT;i++){
    int sig = run_one(&T[i]);
    const char *r = sig==SIGABRT ? "PROTECTED (SIGABRT)"
                  : sig==SIGSEGV ? "UNPROTECTED (SIGSEGV, OOB write executed)"
                  : "inconclusive (no fault)";
    printf("  %-16s %-7s  %s\n", T[i].name, T[i].family, r);
  }
  return 0;
}
