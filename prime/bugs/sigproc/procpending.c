/* SigPnd in /proc/PID/status */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>

static unsigned long field (const char *name)
{
  char line[300];
  unsigned long v = 0;
  FILE *f = fopen ("/proc/self/status", "r");
  while (fgets (line, sizeof line, f))
    if (!strncmp (line, name, strlen (name)))
      v = strtoul (strchr (line, ':') + 1, NULL, 16);
  fclose (f);
  return v;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sigset_t s, p; sigemptyset (&s); sigaddset (&s, SIGUSR1);
  sigprocmask (SIG_BLOCK, &s, NULL);
  kill (getpid (), SIGUSR1);
  sigpending (&p);
  unsigned long v = field ("SigPnd:") | field ("ShdPnd:"), b = field ("SigBlk:");
  printf ("%s: SIGUSR1 is blocked (SigBlk %lx) and pending (%d), /proc/self/status says SigPnd %lx (expected %lx)\n", v == 1UL << (SIGUSR1 - 1) ? "ok" : "BUG", b, sigismember (&p, SIGUSR1), v, 1UL << (SIGUSR1 - 1));
  return 0;
}
