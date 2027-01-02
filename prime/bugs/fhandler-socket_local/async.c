/* With FIOASYNC, a nonblocking read() or accept() that finds nothing never returns. */
#include "u.h"
static int f (void) { int p[2], on = 1; char c; signal (SIGIO, SIG_IGN); socketpair (AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, p); ioctl (p[0], FIOASYNC, &on); return read (p[0], &c, 1) == -1 && errno == EAGAIN ? 0 : 1; }
static int g (void) { int on = 1, s = socket (AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0); signal (SIGIO, SIG_IGN); unlink ("as"); bind_to (s, "as"); listen (s, 5); ioctl (s, FIOASYNC, &on); return accept (s, 0, 0) == -1 && errno == EAGAIN ? 0 : 1; }
int main (void)
{
  START ();
  int r = timed (f, 3000); printf ("%s: nonblocking read() with FIOASYNC: %s, expected EAGAIN\n", r ? "BUG" : "ok", r ? "loops for ever" : "EAGAIN");
  r = timed (g, 3000); printf ("%s: nonblocking accept() with FIOASYNC: %s, expected EAGAIN\n", r ? "BUG" : "ok", r ? "loops for ever" : "EAGAIN"); unlink ("as");
}
