/* sigwaitinfo() must not reset the action of a signal with SA_RESETHAND. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static void h (int s) {}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = h, .sa_flags = SA_RESETHAND }, o;
  sigset_t s;
  sigaction (SIGUSR1, &sa, NULL);
  sigemptyset (&s);
  sigaddset (&s, SIGUSR1);
  sigprocmask (SIG_BLOCK, &s, NULL);
  raise (SIGUSR1);
  int r = sigwaitinfo (&s, NULL);
  sigaction (SIGUSR1, NULL, &o);
  printf ("%s: sigwaitinfo() = %d, and the handler is %s afterwards\n", o.sa_handler == h ? "ok" : "BUG", r, o.sa_handler == h ? "still set" : o.sa_handler == SIG_DFL ? "SIG_DFL" : "?");
  return 0;
}
