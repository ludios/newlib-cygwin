/* bind() of a UDP port that is in use: the error, and what follows */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  int on = 1;
  INIT;
  server (SOCK_DGRAM, &a);
  int s = socket (AF_INET, SOCK_DGRAM, 0);
  setsockopt (s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  int n = bind (s, (struct sockaddr *) &a, sizeof a), e = errno;
  printf ("%s: bind() with SO_REUSEADDR = %d, %s; expected EADDRINUSE\n", n && e == EADDRINUSE ? "ok" : "BUG", n, strerror (e));
  s = socket (AF_INET, SOCK_DGRAM, 0);
  bind (s, (struct sockaddr *) &a, sizeof a);	/* Fails */
  n = setsockopt (s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  printf ("%s: after a failed bind(), setsockopt(SO_REUSEADDR) = %d, %s; expected 0\n", n ? "BUG" : "ok", n, n ? strerror (errno) : "");
}
