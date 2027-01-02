/* recv() with MSG_WAITALL, which has no effect for datagrams */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  char data[10];
  INIT;
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  sendto (s, "hello", 5, 0, (struct sockaddr *) &a, sizeof a);
  ssize_t n = recv (r, data, sizeof data, MSG_WAITALL);
  printf ("%s: recv() = %zd, %s; expected 5\n", n == 5 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "");
}
