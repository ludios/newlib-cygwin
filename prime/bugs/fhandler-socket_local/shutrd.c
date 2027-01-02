/* What has arrived before shutdown (SHUT_RD) can't be read anymore. */
#include "u.h"
int main (void)
{
  START (); int p[2]; char b[4]; socketpair (AF_UNIX, SOCK_STREAM, 0, p); write (p[0], "0123", 4); poll (&(struct pollfd) { p[1], POLLIN }, 1, 1000); shutdown (p[1], SHUT_RD);
  int r = recv (p[1], b, 4, MSG_DONTWAIT); printf ("%s: recv() of what was there before shutdown (SHUT_RD): %d, expected 4\n", r == 4 ? "ok" : "BUG", r);
}
