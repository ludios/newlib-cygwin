/* sendmsg() with msg_iovlen 0 sends an empty datagram */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  char data[10];
  struct timeval tv = { 2 };
  INIT;
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  setsockopt (r, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  struct msghdr m = { .msg_name = &a, .msg_namelen = sizeof a };
  ssize_t n = sendmsg (s, &m, 0), k = recv (r, data, sizeof data, 0);
  printf ("%s: sendmsg() = %zd, recv() = %zd, %s; expected 0 and 0\n", n || k ? "BUG" : "ok", n, k, k ? strerror (errno) : "");
}
