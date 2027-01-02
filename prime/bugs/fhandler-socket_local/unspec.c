/* connect() with AF_UNSPEC can't disconnect a datagram socket if the length is only that of sa_family. */
#include "u.h"
int main (void)
{
  START (); int s = socket (AF_UNIX, SOCK_DGRAM, 0), c = socket (AF_UNIX, SOCK_DGRAM, 0); unlink ("dg"); bind_to (s, "dg"); connect_to (c, "dg"); struct sockaddr a = { .sa_family = AF_UNSPEC };
  int r = connect (c, &a, sizeof a.sa_family), e = errno; printf ("%s: connect (AF_UNSPEC) with a length of %zu: %d (%s), expected 0\n", r ? "BUG" : "ok", sizeof a.sa_family, r, err (r ? e : 0)); unlink ("dg");
}
