/* Dissolve the association of an IPv6 UDP socket as connect(2) describes it */
#include "net.h"
int main (void)
{
  struct sockaddr_in6 a = { .sin6_family = AF_INET6, .sin6_addr = IN6ADDR_LOOPBACK_INIT, .sin6_port = htons (9) };
  struct sockaddr none = { AF_UNSPEC };
  socklen_t len = sizeof a;
  INIT;
  int s = socket (AF_INET6, SOCK_DGRAM, 0);
  if (connect (s, (struct sockaddr *) &a, sizeof a)) die ("connect");
  int n = connect (s, &none, sizeof none), e = errno, m = getpeername (s, (struct sockaddr *) &a, &len);
  printf ("%s: connect(AF_UNSPEC) = %d, %s; then getpeername() = %d; expected 0 and -1\n", n || !m ? "BUG" : "ok", n, n ? strerror (e) : "", m);
}
