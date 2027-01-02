/* A blocked, pending signal must stay pending after exec() */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sigset_t s, p;
  if (argc == 1)
    {
      sigemptyset (&s); sigaddset (&s, SIGUSR1);
      sigprocmask (SIG_BLOCK, &s, NULL);
      kill (getpid (), SIGUSR1);
      execl ("/proc/self/exe", "x", "y", NULL);
      return 1;
    }
  sigprocmask (SIG_BLOCK, NULL, &s);
  sigpending (&p);
  printf ("%s: after exec(), SIGUSR1 is blocked: %d, and pending: %d (expected 1 and 1)\n", sigismember (&p, SIGUSR1) ? "ok" : "BUG", sigismember (&s, SIGUSR1), sigismember (&p, SIGUSR1));
  return 0;
}
