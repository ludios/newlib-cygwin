/* If the table of 2048 sockets is almost full, socketpair() fails, and leaves the mutex and the event of the first socket open, so its slot stays in use. */
#include "u.h"
#include <sys/resource.h>
static int fds[5000], n;
static void fill (void) { while (n < 5000 && (fds[n] = socket (AF_UNIX, SOCK_DGRAM, 0)) >= 0) n++; }
int main (void)
{
  START ();
  struct rlimit rl; getrlimit (RLIMIT_NOFILE, &rl); rl.rlim_cur = rl.rlim_max; setrlimit (RLIMIT_NOFILE, &rl);
  fill (); printf ("%d sockets, then: %s\n", n, strerror (errno));
  for (int i = 0; i < 20; i++) close (fds[--n]);
  int before = n; fill (); printf ("after closing 20, %d new ones were possible\n", n - before);
  for (int i = 0; i < 20; i++) { close (fds[--n]); int p[2], r = socketpair (AF_UNIX, SOCK_DGRAM, 0, p); if (i == 0) printf ("socketpair() with 1 free slot: %d (%s)\n", r, strerror (errno)); if (r == 0) close (p[0]), close (p[1]); }
  before = n; fill ();
  printf ("%s: after closing 20 others, with a socketpair() after each, %d new ones were possible, expected 20\n", n - before < 20 ? "BUG" : "ok", n - before);
}
