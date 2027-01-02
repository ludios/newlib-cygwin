/* recvfrom() and recvmsg() on a UDP socket with a small buffer for the address */
#include "net.h"
int main (void)
{
  struct sockaddr_in a, from;
  char data[10];
  socklen_t len = 8;
  INIT;
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  sendto (s, "hello", 5, 0, (struct sockaddr *) &a, sizeof a);
  ssize_t n = recvfrom (r, data, sizeof data, 0, (struct sockaddr *) &from, &len);
  printf ("%s: recvfrom() = %zd, %s, length %d; expected 5 and 16\n", n == 5 && len == 16 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "", (int) len);
  if (n != 5)
    {
      struct pollfd p = { r, POLLIN };
      n = poll (&p, 1, 1000);
      printf ("%s: then poll(POLLIN) = %zd, although the datagram is still there\n", n ? "ok" : "BUG", n);
    }
}
