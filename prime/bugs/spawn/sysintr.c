/* A signal handler must not end system(). Runs on Linux, too. */
#include "run.h"
static void h (int s) { }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = h };
  sigaction (SIGALRM, &sa, NULL);
  alarm (1); errno = 0;
  int r = system ("sleep 3; exit 5"), e = errno;
  int left = waitpid (-1, NULL, WNOHANG) == 0;
  printf ("%s system(), while SIGALRM arrives: 0x%x, %s, %s (expected: 0x500)\n", r == 0x500 ? "ok " : "BUG", r, strerror (e), left ? "the command still runs" : "no child left");
  return 0;
}
