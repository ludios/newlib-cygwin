/* By default, an IPv6 socket also serves IPv4 clients (RFC 3493, POSIX) */
#include "net.h"
int main (void)
{
  struct sockaddr_in6 a = { .sin6_family = AF_INET6 };
  struct sockaddr_in b = loopback ();
  socklen_t len = sizeof a, vlen = sizeof (int);
  int v = 0;
  INIT;
  int l = socket (AF_INET6, SOCK_STREAM, 0);
  getsockopt (l, IPPROTO_IPV6, IPV6_V6ONLY, &v, &vlen);
  if (bind (l, (struct sockaddr *) &a, sizeof a) || listen (l, 5) || getsockname (l, (struct sockaddr *) &a, &len)) die ("listen");
  b.sin_port = a.sin6_port;
  int n = connect (socket (AF_INET, SOCK_STREAM, 0), (struct sockaddr *) &b, sizeof b), e = errno;
  printf ("%s: IPV6_V6ONLY is %d, and connect() to 127.0.0.1 = %d, %s; expected 0 and 0\n", v || n ? "BUG" : "ok", v, n, n ? strerror (e) : "");
}
