/* recvmsg() with a control buffer that is too small for the two messages */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  int on = 1, status;
  INIT;
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  setsockopt (r, IPPROTO_IP, IP_PKTINFO, &on, sizeof on);
  setsockopt (r, IPPROTO_IP, IP_RECVTTL, &on, sizeof on);
  sendto (s, "hello", 5, 0, (struct sockaddr *) &a, sizeof a);
  pid_t pid = fork ();
  if (!pid)
    {
      static char data[10], control[128];
      size_t size = CMSG_SPACE (sizeof (struct in_pktinfo));	/* Only for the first one */
      struct iovec io = { data, sizeof data };
      struct msghdr m = { .msg_iov = &io, .msg_iovlen = 1, .msg_control = control, .msg_controllen = size };
      ssize_t n = recvmsg (r, &m, 0);
      printf ("recvmsg = %zd, msg_controllen = %d, size of the buffer %d\n", n, (int) m.msg_controllen, (int) size);
      _exit (m.msg_controllen > size);
    }
  if (ended (pid, 5000, &status))
    return puts (status ? "BUG: msg_controllen is larger than the buffer" : "ok: recvmsg() returns"), 0;
  kill (pid, SIGKILL);
  printf ("BUG: recvmsg() doesn't return within 5 s, although a datagram is there; SIGKILL %s\n",
	  ended (pid, 3000, &status) ? "ends it" : "doesn't end it");
}
