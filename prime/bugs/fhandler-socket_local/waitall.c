/* recv() with MSG_WAITALL fails on a datagram socket. */
#include "u.h"
int main (void)
{
  START (); int p[2]; char b[4]; socketpair (AF_UNIX, SOCK_DGRAM, 0, p); write (p[0], "0123", 4); int r = recv (p[1], b, 4, MSG_WAITALL), e = errno;
  printf ("%s: recv (MSG_WAITALL) on a datagram socket: %d (%s), expected 4\n", r == 4 ? "ok" : "BUG", r, err (r < 0 ? e : 0));
}
