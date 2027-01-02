/* A connected UDP socket learns that nobody listens on the port */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  struct timeval tv = { 3 };
  char c;
  INIT;
  close (server (SOCK_DGRAM, &a));
  int s = socket (AF_INET, SOCK_DGRAM, 0);
  setsockopt (s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  connect (s, (struct sockaddr *) &a, sizeof a);
  send (s, "x", 1, 0);
  ssize_t n = recv (s, &c, 1, 0);
  printf ("%s: recv() = %zd, %s; expected ECONNREFUSED, not a timeout\n", errno == ECONNREFUSED ? "ok" : "BUG", n, strerror (errno));
}
