/* A profiler looks at the registers in the ucontext_t. */
#include <signal.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/time.h>
#include <ucontext.h>
#include <unistd.h>

#ifdef __CYGWIN__
#define RIP(u) ((u)->uc_mcontext.rip)
#define RSP(u) ((u)->uc_mcontext.rsp)
#define RBX(u) ((u)->uc_mcontext.rbx)
#else
#define RIP(u) ((u)->uc_mcontext.gregs[REG_RIP])
#define RSP(u) ((u)->uc_mcontext.gregs[REG_RSP])
#define RBX(u) ((u)->uc_mcontext.gregs[REG_RBX])
#endif

static volatile int n, inside, rbxok, rspok;
static uintptr_t last, lastsp, sp;
extern char loop_start[], loop_end[];
static void h (int sig, siginfo_t *si, void *p)
{
  ucontext_t *u = p;
  last = RIP (u);
  lastsp = RSP (u);
  if (last >= (uintptr_t) loop_start && last < (uintptr_t) loop_end)
    inside++;
  if (RBX (u) == 0x1234567)
    rbxok++;
  if (lastsp == sp)
    rspok++;
  n++;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_sigaction = h, .sa_flags = SA_SIGINFO };
  struct itimerval it = { { 0, 20000 }, { 0, 20000 } };
  sigaction (SIGALRM, &sa, NULL);
  setitimer (ITIMER_REAL, &it, NULL);
  __asm__ volatile ("mov %%rsp,%0\n mov $0x1234567,%%ebx\nloop_start: cmpl $20,%1\n jl loop_start\n nop\nloop_end: nop\n" : "=m" (sp) : "m" (n) : "rbx", "cc");
  printf ("%s: %d of %d signals had an instruction pointer in the loop at %p; the last one was %#lx; rbx right %d times, rsp %d times; the last rsp was %#lx, in the loop %#lx\n", inside == n && rbxok == n && rspok == n ? "ok" : "BUG", inside, n, loop_start, (long) last, rbxok, rspok, (long) lastsp, (long) sp);
  return 0;
}
