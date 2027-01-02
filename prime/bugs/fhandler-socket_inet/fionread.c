/* FIONREAD on a UDP socket returns the size of the next datagram */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  int size = -1;
  INIT;
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  sendto (s, "hello", 5, 0, (struct sockaddr *) &a, sizeof a);
  sendto (s, "hello, world", 12, 0, (struct sockaddr *) &a, sizeof a);
  usleep (100000);
  ioctl (r, FIONREAD, &size);
  printf ("%s: FIONREAD = %d, expected 5\n", size == 5 ? "ok" : "BUG", size);
}
