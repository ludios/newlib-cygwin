/* A blocked, pending signal with an SA_SIGINFO handler holds back others */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

static volatile int got;
static void h1 (int s, siginfo_t *i, void *c) {}
static void h2 (int s) { got = s; }
static void try (const char *what, int a, int b)
{
  struct sigaction sa = {};
  sigset_t set;
  sigemptyset (&set); sigaddset (&set, a);
  sigprocmask (SIG_BLOCK, &set, NULL);
  sa.sa_sigaction = h1; sa.sa_flags = SA_SIGINFO; sigaction (a, &sa, NULL);
  signal (b, h2);
  got = 0;
  kill (getpid (), a);
  kill (getpid (), b);
  for (int i = 0; i < 20 && !got; i++) usleep (100000);
  printf ("%s: %s: 2 s after kill (getpid (), %d), its handler has%s run (expected: has)\n",
	  got ? "ok" : "BUG", what, b, got ? "" : " not");
  sigprocmask (SIG_UNBLOCK, &set, NULL);
  usleep (100000);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("SIGUSR1 with SA_SIGINFO is blocked and pending", SIGUSR1, SIGTERM);
  try ("SIGRTMIN is blocked and pending", SIGRTMIN, SIGRTMIN + 1);
  return 0;
}
