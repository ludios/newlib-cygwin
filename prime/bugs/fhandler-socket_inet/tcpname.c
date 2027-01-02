/* recvfrom() and recvmsg() on a connected TCP socket don't return an address */
#include "net.h"
int main (void)
{
  struct sockaddr_in from;
  socklen_t len = sizeof from;
  char data[10];
  int p[2];
  struct iovec io = { data, sizeof data };
  struct msghdr m = { .msg_name = &from, .msg_namelen = sizeof from, .msg_iov = &io, .msg_iovlen = 1 };
  INIT;
  tcp_pair (p);
  send (p[0], "hello", 5, 0);
  recvmsg (p[1], &m, MSG_PEEK);
  printf ("%s: recvmsg() sets msg_namelen to %d and msg_flags to %#x, expected 0 and 0\n", m.msg_namelen || m.msg_flags ? "BUG" : "ok", (int) m.msg_namelen, m.msg_flags);
  memset (&from, 0x55, sizeof from);
  ssize_t n = recvfrom (p[1], data, sizeof data, 0, (struct sockaddr *) &from, &len);
  printf ("%s: recvfrom() sets the length to %d, and the family is %#x, expected 0\n", len ? "BUG" : "ok", (int) len, from.sin_family);
  n = sendto (p[1], data, n, 0, (struct sockaddr *) &from, len);
  printf ("%s: sendto() with that address = %zd, %s; expected 5\n", n == 5 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "");
}
