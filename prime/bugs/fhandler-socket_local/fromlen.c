/* recvfrom() on a datagram socket fails if the buffer for the address has less than 16 bytes.  Then even poll() doesn't see the other datagrams anymore. */
#include "u.h"
int main (void)
{
  START (); int p[2]; char b[4]; struct sockaddr_un from; socketpair (AF_UNIX, SOCK_DGRAM, 0, p); for (int i = 0; i < 3; i++) write (p[0], "0123", 4); usleep (50000);
  socklen_t l = 10; int r = recvfrom (p[1], b, 4, 0, (void *) &from, &l), e = errno;
  printf ("%s: recvfrom() with *fromlen = 10: %d (%s), expected 4\n", r == 4 ? "ok" : "BUG", r, err (r < 0 ? e : 0));
  r = poll (&(struct pollfd) { p[1], POLLIN }, 1, 2000);
  printf ("%s: 2 or 3 datagrams are still there, and poll() returns %d after up to 2 s, expected 1\n", r == 1 ? "ok" : "BUG", r);
}
