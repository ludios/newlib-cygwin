/* recvmsg() doesn't tell that it has cut off a datagram. */
#include "u.h"
int main (void)
{
  START ();
  int p[2]; char b[4]; socketpair (AF_UNIX, SOCK_DGRAM, 0, p); write (p[0], "0123456789", 10); write (p[0], "0123", 4);
  struct iovec iov = { b, 4 }; struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1 };
  int r = recvmsg (p[1], &m, 0); printf ("%s: recvmsg() of 4 bytes of a datagram of 10: %d, msg_flags 0x%x, expected MSG_TRUNC (0x%x)\n", m.msg_flags & MSG_TRUNC ? "ok" : "BUG", r, m.msg_flags, MSG_TRUNC);
  poll (&(struct pollfd) { p[1], POLLIN }, 1, 1000); r = recvmsg (p[1], &m, MSG_PEEK); printf ("%s: recvmsg (MSG_PEEK): %d, msg_flags 0x%x, expected 0\n", m.msg_flags ? "BUG" : "ok", r, m.msg_flags);
}
