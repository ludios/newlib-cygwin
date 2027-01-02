/* SIGCONT doesn't discard a pending stop signal, and the other way around */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/wait.h>

static void h (int s) {}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sigset_t s, p;
  sigemptyset (&s); sigaddset (&s, SIGTSTP);
  sigprocmask (SIG_BLOCK, &s, NULL);
  kill (getpid (), SIGTSTP);
  kill (getpid (), SIGCONT);
  sigpending (&p);
  printf ("%s: SIGTSTP blocked and pending, then SIGCONT: is SIGTSTP still pending: %d (expected 0)\n", sigismember (&p, SIGTSTP) ? "BUG" : "ok", sigismember (&p, SIGTSTP));
  signal (SIGTSTP, SIG_IGN); signal (SIGTSTP, SIG_DFL);

  signal (SIGCONT, h);
  sigemptyset (&s); sigaddset (&s, SIGCONT); sigaddset (&s, SIGTSTP);
  sigprocmask (SIG_BLOCK, &s, NULL);
  kill (getpid (), SIGCONT);
  kill (getpid (), SIGTSTP);
  sigpending (&p);
  printf ("%s: SIGCONT blocked and pending, then SIGTSTP: is SIGCONT still pending: %d (expected 0)\n", sigismember (&p, SIGCONT) ? "BUG" : "ok", sigismember (&p, SIGCONT));
  signal (SIGTSTP, SIG_IGN);

  return 0;
}
