/* A SA_SIGINFO handler changes the instruction pointer in its ucontext_t to
   go on after the faulting instruction. */
#include <signal.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>

#ifdef __CYGWIN__
#define RIP(u) ((u)->uc_mcontext.rip)
#else
#define RIP(u) ((u)->uc_mcontext.gregs[REG_RIP])
#endif

static volatile int calls;
static void handler (int sig, siginfo_t *si, void *p)
{
  ucontext_t *u = p;
  if (++calls > 3)
    {
      printf ("BUG: the handler skips the faulting instruction, but is called again and again\n");
      _exit (1);
    }
  RIP (u) += 2;			/* ud2 has 2 bytes */
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_sigaction = handler, .sa_flags = SA_SIGINFO };
  sigaction (SIGILL, &sa, NULL);
  __asm__ volatile ("ud2");
  printf ("ok: went on after the instruction, %d call\n", calls);
  return 0;
}
