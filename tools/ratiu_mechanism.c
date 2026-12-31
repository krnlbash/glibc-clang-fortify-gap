#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#define CB(x) __attribute__((counted_by(x)))
#define AI static inline __attribute__((always_inline,artificial))
struct cb { size_t n; char *d CB(n); };
char SRC[8192];
/* V1 PLAIN (current glibc mem*): plain pointer, __bdos computed inside the inline */
AI void* mc_plain(void*__restrict dd,const void*__restrict s,size_t n){
  return __builtin___memcpy_chk(dd,s,n,__builtin_dynamic_object_size(dd,0));
}
/* V2 CORRECT overload: pass_dynamic_object_size(0) + __bdos(,0) - MODES MATCH (the proper fix) */
AI void* mc_ok(void *const __restrict dd __attribute__((pass_dynamic_object_size(0))),
               const void*__restrict s,size_t n){
  return __builtin___memcpy_chk(dd,s,n,__builtin_dynamic_object_size(dd,0));
}
/* V3 MISMATCHED overload: pass mode(1) but query mode(0) - mimics glibc wmemcpy bug */
AI void* mc_bad(void *const __restrict dd __attribute__((pass_dynamic_object_size(1))),
                const void*__restrict s,size_t n){
  return __builtin___memcpy_chk(dd,s,n,__builtin_dynamic_object_size(dd,0));
}
__attribute__((noinline)) void h_plain(struct cb*s){ mc_plain(s->d,SRC,s->n+16); }
__attribute__((noinline)) void h_ok  (struct cb*s){ mc_ok (s->d,SRC,s->n+16); }
__attribute__((noinline)) void h_bad (struct cb*s){ mc_bad(s->d,SRC,s->n+16); }
static char* guarded(size_t n){ long pg=sysconf(_SC_PAGESIZE);
  char*m=mmap(0,2*pg,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); mprotect(m+pg,pg,PROT_NONE); return m+pg-n; }
static const char* nm(int s){return s==SIGABRT?"SIGABRT (fortify CAUGHT)":s==SIGSEGV?"SIGSEGV (unchecked OOB)":"exit0";}
static int sig(void(*f)(struct cb*)){ pid_t c=fork(); if(!c){close(2);struct cb s={40,guarded(40)};f(&s);_exit(0);} int st;waitpid(c,&st,0);return WIFSIGNALED(st)?WTERMSIG(st):0; }
int main(void){ memset(SRC,65,8191);
  printf("  PLAIN wrapper (current glibc mem*)        : %s\n", nm(sig(h_plain)));
  printf("  CORRECT overload pass(0)+bdos(0) [fix]    : %s\n", nm(sig(h_ok)));
  printf("  MISMATCH overload pass(1)+bdos(0) [wmem*] : %s\n", nm(sig(h_bad)));
  return 0; }
