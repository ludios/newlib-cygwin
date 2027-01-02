/* recvmsg() on a UDP socket with a pointer in msg_control, but msg_controllen 0 */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  char data[10], control[64];
  struct iovec io = { data, sizeof data };
  struct msghdr m = { .msg_iov = &io, .msg_iovlen = 1, .msg_control = control, .msg_controllen = 0 };
  INIT;
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  sendto (s, "hello", 5, 0, (struct sockaddr *) &a, sizeof a);
  ssize_t n = recvmsg (r, &m, 0);
  printf ("%s: recvmsg() = %zd, %s; expected 5\n", n == 5 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "");
  if (n != 5)
    {
      struct pollfd p = { r, POLLIN };
      n = poll (&p, 1, 1000);
      printf ("%s: then poll(POLLIN) = %zd, although the datagram is still there\n", n ? "ok" : "BUG", n);
    }
}
