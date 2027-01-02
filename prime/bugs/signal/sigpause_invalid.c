/* sigpause() with an invalid signal must fail with EINVAL, not wait. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>

static void handler (int sig) { }
#ifdef __CYGWIN__
int __xpg_sigpause (int);
#define sigpause __xpg_sigpause
#else
int __xpg_sigpause (int);
#define sigpause __xpg_sigpause
#endif

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGALRM, handler);
  alarm (2);
  int r = sigpause (1000);
  int e = errno;
  printf ("%s: sigpause (1000) returned %d, errno %d, %s, expected EINVAL (%d) at once\n", e == EINVAL ? "ok" : "BUG", r, e, alarm (0) ? "at once" : "only after SIGALRM", EINVAL);
  return 0;
}
