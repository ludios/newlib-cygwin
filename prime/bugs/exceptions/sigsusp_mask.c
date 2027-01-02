/* While a handler runs during sigsuspend(), the mask must be that of
   sigsuspend() plus the signal, not the old one. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

static volatile int usr1, usr2, in1, blocked2 = -1, order;
static void h1 (int s)
{
  sigset_t m;
  sigprocmask (SIG_BLOCK, NULL, &m);
  blocked2 = sigismember (&m, SIGUSR2);
  usr1 = ++order;
  kill (getpid (), SIGUSR2);
  in1 = usr2;
}
static void h2 (int s) { usr2 = ++order; }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sigset_t block, none;
  sigemptyset (&none);
  sigemptyset (&block);
  sigaddset (&block, SIGUSR1);
  sigaddset (&block, SIGUSR2);
  signal (SIGUSR1, h1);
  signal (SIGUSR2, h2);
  sigprocmask (SIG_BLOCK, &block, NULL);
  kill (getpid (), SIGUSR1);
  sigsuspend (&none);
  if (blocked2 || !in1)
    printf ("BUG: SIGUSR2 is %sblocked in the handler called by sigsuspend() with an empty mask, and its handler ran %s; expected: not blocked, at once\n", blocked2 ? "" : "not ", usr2 ? "later" : "never");
  else
    printf ("ok: SIGUSR2 isn't blocked in the handler\n");
  /* two pending signals */
  order = usr1 = usr2 = 0;
  signal (SIGUSR1, h2);
  signal (SIGUSR2, h2);
  kill (getpid (), SIGUSR1);
  kill (getpid (), SIGUSR2);
  sigsuspend (&none);
  printf ("%d of 2 pending signals were handled when sigsuspend() returned (Linux: 2)\n", order);
  return 0;
}
