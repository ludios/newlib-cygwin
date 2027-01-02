/* sendto() from a datagram socket to the name of a stream socket succeeds. */
#include "u.h"
int main (void)
{
  START (); int st = socket (AF_UNIX, SOCK_STREAM, 0); unlink ("st"); bind_to (st, "st"); listen (st, 5); struct sockaddr_un a = un ("st");
  int r = sendto (socket (AF_UNIX, SOCK_DGRAM, 0), "x", 1, 0, (void *) &a, sizeof a), e = errno;
  printf ("%s: sendto() a stream socket: %d (%s), expected -1 (%s)\n", r < 0 ? "ok" : "BUG", r, err (r < 0 ? e : 0), strerror (EPROTOTYPE)); unlink ("st");
}
