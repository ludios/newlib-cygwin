/* connect() and sendto() of a datagram socket succeed although the receiver has ended. */
#include "u.h"
int main (void)
{
  START (); int s = socket (AF_UNIX, SOCK_DGRAM, 0), c = socket (AF_UNIX, SOCK_DGRAM, 0); unlink ("dg"); bind_to (s, "dg"); close (s); struct sockaddr_un a = un ("dg");
  int r = connect_to (c, "dg"), e = errno; printf ("%s: connect(): %d (%s), expected -1 (%s)\n", r < 0 ? "ok" : "BUG", r, err (r < 0 ? e : 0), strerror (ECONNREFUSED));
  r = sendto (c, "x", 1, 0, (void *) &a, sizeof a), e = errno; printf ("%s: sendto(): %d (%s), expected -1 (%s)\n", r < 0 ? "ok" : "BUG", r, err (r < 0 ? e : 0), strerror (ECONNREFUSED)); unlink ("dg");
}
